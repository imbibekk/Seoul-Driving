#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
ride=${1:-26}
[[ $ride =~ ^([1-9]|1[0-9]|2[0-6])$ ]] || { echo 'Choose a job from 1 to 26'; exit 2; }
exec ../Seoul.app/Contents/MacOS/Seoul "-Rider=$ride" "-SeoulHour=${2:-2971}" -NoScreenMessages -nosplash
