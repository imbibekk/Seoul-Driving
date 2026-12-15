#!/bin/bash
# Same album, same mapped viewpoints and clock presets, with and without the inferred street infrastructure.
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
for variant in Current Earlier;do
 log="$PWD/Saved/Logs/Alleys-$variant-$(date +%Y%m%d-%H%M%S)-$$.log"
 args=(-ArchitectureReview -AlleyTour -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720)
 if [[ "$variant" == Earlier ]];then args+=(-EarlierAlleys);fi
 "$exe" "${args[@]}" > "$log" 2>&1
 folder=$(sed -n 's/.*PHOTO_DONE 25 previous 0 frames 0 //p' "$log" |tail -1|tr -d '\r')
 if [[ ! -d "$folder" || $(grep -c 'PHOTO_AT ' "$log") != 25 ]] || grep -Eq 'PHOTO_BAD|Fatal error:|Failed to compile Material|CITY_DATA_ERROR' "$log";then echo "Check $log"; exit 4; fi
 if [[ "$variant" == Current ]];then
   [[ -s "$folder/Viewfinder.png" ]] || exit 5
   [[ $(grep -Ec 'ALLEY_AT .* poles [1-9][0-9]* spans [1-9][0-9]* drops [1-9][0-9]* lamps [1-9][0-9]*' "$log") == 25 ]] || exit 6
 else
   [[ $(grep -c 'poles 0 spans 0 drops 0 lamps 0' "$log") == 25 ]] || exit 7
 fi
 for ((i=0;i<25;i++));do
  for j in 0 1 2;do
   printf -v shot 'View_%02d_%d.png' "$i" "$j"
   [[ -s "$folder/$shot" ]] || exit 8
  done
 done
 echo "Checked all 25 $variant streets in three lighting modes. Captures in $folder"
done
