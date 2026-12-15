#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
stop=${1:-1}
[[ "$stop" =~ ^([1-9]|1[0-2])$ ]] || { echo "Enter a stop from 1 to 12."; exit 2; }
exec ../Seoul.app/Contents/MacOS/Seoul "-Palace=$stop"
