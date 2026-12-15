#!/bin/bash
set -euo pipefail
d=${1:?Pass the folder printed after SHIFT_FILM_OK}
output=${2:?Pass an unused MP4 file path}
bytes=$(wc -c < "$d/Street.pcm")
frames=$((bytes/2000))
(( frames > 0 && bytes == frames*2000 )) || exit 2
for ((i=1;i<=frames;i++)); do
 printf -v name 'Street_%04d.png' "$i"
 [[ -s "$d/$name" ]] || { echo "Missing $name"; exit 3; }
done
printf -v next 'Street_%04d.png' "$((frames+1))"
[[ ! -e "$d/$next" ]] || exit 4
ffmpeg -n -loglevel error -framerate 24 -start_number 1 -i "$d/Street_%04d.png" \
 -f s16le -ar 24000 -ac 1 -i "$d/Street.pcm" -map 0:v -map 1:a \
 -vf 'tpad=stop_mode=clone:stop_duration=2' -af "volume=${3:-0}dB,apad=pad_dur=2" \
 -c:v libx264 -crf 16 -pix_fmt yuv420p -preset fast -c:a aac -b:a 96k \
 -movflags +faststart "$output"
ffprobe -v error -show_entries stream=codec_name,nb_frames,duration "$output"
