#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
src="$1/public/materials"
dst=Content/Seoul/Data
convert_texture() {
 ffmpeg -nostdin -loglevel error -y -i "$src/$1.webp" -frames:v 1 -pix_fmt rgb24 "$dst/$2.png"
}
convert_texture sejong-asphalt Boulevard
convert_texture sejong-asphalt-surface Boulevard_Masks
convert_texture jongno-channel Channel
convert_texture jongno-channel-surface Channel_Masks
swift Tools/markings.swift "$dst/FiveKmh_Masks.png"
swift Tools/guideboards.swift Tools/arterials.tsv "$dst/Wayfinding.png"
