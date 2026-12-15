#!/bin/bash
# Visit all twelve locations at three exposures with and without the new architecture.
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
for variant in Current Earlier;do
 log="$PWD/Saved/Logs/Facades-$variant-$(date +%Y%m%d-%H%M%S)-$$.log"
 args=(-ArchitectureReview -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720)
 prior=0
 if [[ "$variant" == Earlier ]];then args+=(-EarlierFronts); prior=1; fi
 "$exe" "${args[@]}" > "$log" 2>&1
 folder=$(sed -n "s/.*PHOTO_DONE 12 previous $prior frames 0 //p" "$log" |tail -1|tr -d '\r')
 if [[ ! -d "$folder" || $(grep -c 'PHOTO_AT ' "$log") != 12 ]] || grep -Eq 'PHOTO_BAD|Fatal error:|Failed to compile Material|CITY_DATA_ERROR' "$log";then echo "Check $log"; exit 4; fi
 if [[ "$variant" == Current ]];then
   [[ -s "$folder/Viewfinder.png" ]] || exit 5
   [[ $(grep -Ec 'PHOTO_AT .* trim [1-9][0-9]* panels [1-9][0-9]*' "$log") == 12 ]] || exit 6
 else
   [[ $(grep -c 'trim 0 panels 0' "$log") == 12 ]] || exit 7
 fi
 for ((i=0;i<12;i++));do
   for j in 0 1 2;do
     printf -v shot 'View_%02d_%d.png' "$i" "$j"
     [[ -s "$folder/$shot" ]] || exit 8
   done
 done
 echo "Checked 12 $variant locations in three lighting modes. Captures in $folder"
done
