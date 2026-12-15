#!/bin/bash
set -eu
cd "$(dirname "$0")"
station=${1:-305}
[[ $station =~ ^[1-9][0-9]{1,4}$ ]] || { echo 'Pass a numeric station ID.';exit 2; }
exec ../Seoul.app/Contents/MacOS/Seoul "-BikeStation=$station"
