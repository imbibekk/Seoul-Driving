#!/bin/bash
set -eu
cd "$(dirname "$0")"
index=${1:-5601}
[[ $index =~ ^[0-9]{1,4}$ && $((10#$index)) -lt 8784 ]] || { echo 'Choose a KST hour from 0 to 8783.'; exit 2; }
exec ../Seoul.app/Contents/MacOS/Seoul "-WeatherHour=$index"
