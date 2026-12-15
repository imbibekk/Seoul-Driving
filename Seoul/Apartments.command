#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
district=${1:-13}
[[ "$district" =~ ^([1-9]|1[0-9]|2[0-5])$ ]] || { echo "Enter a district from 1 to 25."; exit 2; }
exec ../Seoul.app/Contents/MacOS/Seoul "-Apartment=$district"
