#!/bin/bash
# Run in a project copy. Rebuilds source-controlled geography, not Unreal shaders.
set -euo pipefail
[[ $# -ge 1 && $# -le 2 ]] || { echo "Usage: Tools/rebuild_footways.sh input-directory [scratch-directory]"; exit 2; }
raw=$(cd "$1" && pwd -P)
project=$(cd "$(dirname "$0")/.." && pwd -P)
scratch="${2:-$project/Intermediate/FootwayCache}"
mkdir -p "$scratch"
cache=$(cd "$scratch" && pwd -P)
cd "$project"
python="${PYTHON:-python3}"
osm="${OSM_PYTHON:-$python}"
export PYTHONHASHSEED=0
test -f "$raw/Seoul.osm.pbf" && test -s "$raw/Atlas/roads.jsonl" && test -s "$raw/Atlas/xref.json" || {
  echo "Use the local Seoul-Walk-Data directory with its Atlas subdirectory."
  exit 2
}
if [[ -f "$raw/SHA256SUMS.txt" ]]; then
  ( cd "$raw" && shasum -a 256 -c SHA256SUMS.txt )
fi
"$python" -B -c 'import shapely,numpy,pyproj,openpyxl,shapefile,hashlib;assert hasattr(hashlib,"file_digest")'
"$osm" -B -c 'import osmium'
mkdir -p Content/Metro/Footways Reference/Footways
build_step(){
  echo "Preparing $1"
  local task="$1"
  shift
  "$python" -B -u "Tools/footway_$task.py" "$@"
}
"$osm" -B Tools/footway_osm.py "$raw/Seoul.osm.pbf" "$cache"
build_step source "$raw" "$raw" "$cache"
cp "$cache/sources.json" Reference/Footways/Sources.json
build_step roads "$raw/Atlas" "$cache"
build_step check "$cache"
build_step section "$raw" "$cache"
build_step space "$cache"
build_step paths "$cache"
build_step crossings "$cache"
build_step gaps "$cache" "$raw/Atlas"
build_step alignment "$cache"
build_step reservations "$cache"
build_step sites "$cache"
build_step surface "$cache" "$raw"
build_step audit "$cache"
"$python" -B Tests/crowds.py
"$python" -B Tests/footways.py
clang++ -std=c++20 -O2 -Wall -Wextra -Werror -ISource/Seoul/Public Tests/crosswalk.cpp -o "$cache/TestCrossings"
"$cache/TestCrossings"
echo "Finished. Follow Footways.md to package and run the in-game camera checks."
