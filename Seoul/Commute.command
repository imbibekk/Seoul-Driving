#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
district=${1:-16}
hour=${2:-3056}
[[ $district =~ ^([1-9]|1[0-9]|2[0-5])$ ]] || { echo 'Choose a district from 1 to 25'; exit 2; }
[[ $hour =~ ^(0|[1-9][0-9]{0,3})$ ]] && ((hour<8760)) || { echo 'Choose a 2025 hour from 0 to 8759'; exit 2; }
exec ../Seoul.app/Contents/MacOS/Seoul "-Commute=$district" "-SeoulHour=$hour" -NoScreenMessages -nosplash
