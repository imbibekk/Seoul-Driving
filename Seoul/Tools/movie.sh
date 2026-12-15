#!/bin/bash
# Render the 480 deterministic Unreal game frames with the corresponding PCM.
set -euo pipefail
src=${1:?Pass the folder printed by -StreetFilm}
out=${2:?Pass a fresh .mp4 output path}
[[ $(stat -f %z "$src/Drive.pcm") == 960000 ]]
for ((i=0;i<480;i++));do
 printf -v f 'Drive_%04d.png' "$i"
 test -s "$src/$f"
done
ffmpeg -n -loglevel error -framerate 24 -start_number 0 -i "$src/Drive_%04d.png" -f s16le -ar 24000 -ac 1 -i "$src/Drive.pcm" -map 0:v -map 1:a -c:v libx264 -crf 16 -pix_fmt yuv420p -preset fast -c:a aac -b:a 96k -movflags +faststart "$out"
