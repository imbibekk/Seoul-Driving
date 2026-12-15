#!/bin/bash
set -eu
cd "$(dirname "$0")"
district=${1:-16}
[[ $district =~ ^([1-9]|1[0-9]|2[0-5])$ ]] || { echo "Choose a district from 1 to 25"; exit 2; }
exec ../Seoul.app/Contents/MacOS/Seoul "-StreetWalk=$district"
