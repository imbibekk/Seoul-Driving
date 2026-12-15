#!/bin/bash
set -eu
cd "$(dirname "$0")"
id=${1:-1}
[[ $id =~ ^[1-6]$ ]] || { echo "Choose a car from 1 to 6.";exit 2; }
exec ../Seoul.app/Contents/MacOS/Seoul "-RoadCar=$id"
