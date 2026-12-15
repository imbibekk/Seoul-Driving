#!/bin/bash
# Use the editor's standalone game mode, or the packaged Development executable.
set -euo pipefail
cd "$(dirname "$0")"
mode=-HongdaeReview
case "${1:-}" in
  --route271) mode=-HongdaeRoute271; prefix=Route271; count=144; label=Route271; kind=bus; token=SEOUL_ROUTE271_OK; shift;;
  --lane) mode=-HongdaeLane; prefix=Lane; count=144; label=Lane; kind=lane; token=SEOUL_LANE_OK; shift;;
  --hotels) mode=-HongdaeHotels; prefix=Hotel; count=192; label=Hotels; kind=hotel; token=SEOUL_HOTELS_OK; shift;;
  --exit9) mode=-HongdaeExit9; prefix=Exit9; count=96; label=Exit9; kind=station; token=SEOUL_EXIT9_OK; shift;;
esac
if [[ "${1:-}" == --app ]]; then
  app="${2:-}"
  if ! [[ -f "$app/Contents/Info.plist" ]]; then
    echo "Supply --app followed by a packaged Seoul.app"
    exit 2
  fi
  executable=$(plutil -extract CFBundleExecutable raw -o - "$app/Contents/Info.plist")
  if [[ -z "$executable" || "$executable" == */* || ! -x "$app/Contents/MacOS/$executable" ]]; then
    echo "Invalid game executable in $app"
    exit 2
  fi
  run=("$app/Contents/MacOS/$executable" /Game/Seoul/Hongdae)
else
  engine="${1:-${UE_ROOT:-/Users/Shared/Epic Games/UE_5.7}}"
  engine="${engine%/}"
  engine="${engine%/Engine}"
  editor="$engine/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
  if ! [[ -s Content/Seoul/Hongdae.umap && -x "$editor" ]]; then
    echo 'An imported Hongdae level and Unreal Editor are required. Run Prepare.command first.'
    exit 2
  fi
  run=("$editor" "$PWD/Seoul.uproject" /Game/Seoul/Hongdae -game)
fi
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/SeoulPlay-$(date +%Y%m%d-%H%M%S)-$$.log"
# A sandboxed Mac app can write its own captures but cannot open our project log.
# Collect its console output from the host and use its reported capture directory.
"${run[@]}" "$mode" -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 "-abslog=$log" 2>&1 | tee "$log.console"
if [[ ! -s "$log" ]] || ! grep -q 'SEOUL_.*_OK ' "$log"; then log="$log.console"; fi
if [[ "$mode" != -HongdaeReview ]]; then
  if ! grep -q "$token" "$log"; then echo "$label capture failed. See $log"; exit 3; fi
  result=$(sed -n "s/.*$token //p" "$log" | tail -1)
  test -n "$result"
  frames=()
  for ((n=0;n<count;++n)); do
    printf -v name '%s_%04d.png' "$prefix" "$n"
    if [[ ! -s "$result/$name" ]]; then echo "Missing $name in $result"; exit 4; fi
    frames+=("$result/$name")
  done
  SEOUL_FILM="$count" bash Tools/check_frames.sh "${frames[@]}"
  if command -v ffmpeg >/dev/null; then
    ffmpeg -n -loglevel error -framerate 24 -i "$result/${prefix}_%04d.png" -frames:v "$count" -an -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart "$result/Hongdae-$label-Unreal.mp4"
    echo "Saved $result/Hongdae-$label-Unreal.mp4"
  fi
  echo "Verified $count $kind frames in $result"
  exit 0
fi
if ! grep -q SEOUL_PLAY_OK "$log"; then echo "Play test failed. See $log"; exit 3; fi
result=$(sed -n 's/.*SEOUL_PLAY_OK //p' "$log" | tail -1)
test -n "$result"
captures=()
for shot in Drive Walk Courier RedRoad Exit8 PalaceShop YanghwaFirst YanghwaNext NineFirst NineNext NineLast NineShops NineDoor TrackFirst TrackNext TrackLast TrackShop TrackCorner FlagshipSalon FlagshipCourt ShoeWindow MallLink Ginkgo Zelkova PalaceWalk HongikDrive LotteCorner MercureTower MercureEntry HotelWalk; do
  f="$result/$shot.png"
  test -s "$f"
  captures+=("$f")
  meta=$(sips -g pixelWidth -g pixelHeight "$f")
  echo "$meta"
  if ! grep -Eq 'pixelWidth: [1-9][0-9]+' <<< "$meta" || ! grep -Eq 'pixelHeight: [1-9][0-9]+' <<< "$meta"; then
    echo "Invalid capture $f"; exit 4
  fi
done
SEOUL_SIGNS=1 bash Tools/check_frames.sh "${captures[@]}"
echo "Drive, Exit 9, Red Road, Exit 8, shop, displays, 148, 151, 152, 153 Yanghwa-ro, trees and hotel views are in $result"
