#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
n=${1:-13}
[[ "$n" =~ ^([1-9]|1[0-9]|2[0-5])$ ]] || { echo "Choose district 1 through 25";exit 2; }
exec ../Seoul.app/Contents/MacOS/Seoul "-Rooftop=$n"
