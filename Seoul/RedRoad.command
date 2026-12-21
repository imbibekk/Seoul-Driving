#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
exec ../Seoul.app/Contents/MacOS/Seoul -RedRoad "-SeoulHour=${1:-2968}" -NoScreenMessages -nosplash
