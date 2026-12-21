#!/bin/bash
# Generate into a separate directory and compare with the compiled inputs.
# Run from a full checkout with all cached sources. No downloads or API calls.
set -euo pipefail
tools="$(cd "$(dirname "$0")" && pwd)"
project="${PROJECT:-$(cd "$tools/.." && pwd)}"
python="${PYTHON:-python3}"
: "${CACHE:?post-passage graph cache}" "${SURVEY:?NGII HDR1 directory}" "${MANIFEST:?NGII source checks JSON}"
: "${WALK:?local footway cache}" "${ROAD_DATA:?MOCT_LINK cache}" "${SEOUL_FILES:?city workbooks directory}"
: "${TUNNELS:?MOCT annual tunnel inventory, data.go.kr 15081955 CSV}"
: "${AREAS:?SGIS neighbourhood GeoJSON}" "${HUMPS:?OA-15541 A067 ZIP}" "${DEST:?new output directory}"
test ! -e "$DEST" || { echo 'Choose a new DEST directory.' >&2; exit 2; }
mkdir -p "$DEST/generated"
g="$DEST/generated"
cd "$project"
export PYTHONPATH="$tools:$project/Tools${PYTHONPATH:+:$PYTHONPATH}"
hd=(--hd "$SURVEY" --manifest "$MANIFEST")
shared=(--cache "$CACHE" --output "$g")
"$python" "$tools/pilot_visitor_drives.py" --project "$project" --output "$g"
"$python" "$tools/pilot_visitor_areas.py" --project "$project" --boundary "$AREAS" --places "$g/VisitorDrives.json" --output "$g"
"$python" "$tools/pilot_crossing_ground.py" --cache "$WALK" --official "$SEOUL_FILES" "${hd[@]}" --output "$g" --exclusions "${HOLDS:-$project/Reference/Pilot/CrossingHolds.json}"
"$python" "$tools/pilot_visitor_clearance.py" --project "$project" "${shared[@]}" "${hd[@]}"
"$python" "$tools/pilot_visitor_paint.py" --project "$project" --walk "$WALK" "${shared[@]}" --study "$g/CrossingGround.json"
"$python" "$tools/pilot_visitor_humps.py" --project_dir "$project" --walk "$WALK" --humps "$HUMPS" "${shared[@]}" "${hd[@]}"
"$python" "$tools/pilot_visitor_dividers.py" --project "$project" --walk "$WALK" "${shared[@]}" "${hd[@]}"
"$python" "$tools/pilot_samil.py" "${shared[@]}" "${hd[@]}" --official "$ROAD_DATA" --expanded "$DEST/expanded"
"$python" "$tools/pilot_sinwol.py" "${shared[@]}" "${hd[@]}" --official "$ROAD_DATA" \
  --tunnels "$TUNNELS" --source "$DEST/expanded" --expanded "$DEST/sinwol"
"$python" "$tools/pilot_seoripul.py" "${shared[@]}" "${hd[@]}" --official "$ROAD_DATA" \
  --tunnels "$TUNNELS" --source "$DEST/sinwol" --expanded "$DEST/seoripul"
"$python" "$tools/pilot_jongno.py" --root "$project" "${shared[@]}" "${hd[@]}"
"$python" "$tools/pilot_shelters.py" --root "$project" --walk "$WALK" --official "$SEOUL_FILES" "${shared[@]}" "${hd[@]}"
"$python" "$tools/pilot_ddp.py" --root "$project" --output "$g"
"$python" "$tools/pilot_seongsu.py" --root "$project" "${shared[@]}" "${hd[@]}"
"$python" "$tools/pilot_pairs.py" --root "$project" --walk "$WALK" "${shared[@]}" "${hd[@]}"
for file in "$g"/*.inl; do
  cmp "$file" "${PRIVATE:-$project/Source/Seoul/Private}/$(basename "$file")"
done
echo "All generated Unreal inputs match."
