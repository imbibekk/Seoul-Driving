#!/bin/bash
# Make a Development .app in a new archive folder. Signing settings stay local.
set -euo pipefail
cd "$(dirname "$0")"
engine="${1:-${UE_ROOT:-/Users/Shared/Epic Games/UE_5.7}}"
engine="${engine%/}"
engine="${engine%/Engine}"
automation="$engine/Engine/Build/BatchFiles/RunUAT.sh"
if ! [[ -f "$automation" ]]; then
 echo "Unreal Automation Tool is missing at $automation"
 exit 2
fi
base="${2:-$PWD/../Seoul-Builds}"
mkdir -p "$base"
base=$(cd "$base" && pwd -P)
archive=$(mktemp -d "$base/City.XXXXXXXX")
echo "Output directory $archive"
# Do not launch the interactive editor after the level verification pass.
bash Prepare.command "$engine" --build-only
bash "$automation" BuildCookRun "-project=$PWD/Seoul.uproject" -target=Seoul \
 -noP4 -platform=Mac -clientconfig=Development -unattended -utf8output \
 -build -cook -map=/Game/Seoul/City+/Game/Seoul/Hongdae -stage -pak -package -archive \
 "-archivedirectory=$archive" 2>&1 | tee "$archive/Packaging.log"
app=$(find "$archive" -name 'Seoul.app' -type d -prune -print | sed -n '1p')
if ! [[ -n "$app" && -d "$app" ]]; then
 echo "BuildCookRun returned without a Seoul.app bundle. See $archive/Packaging.log"
 exit 3
fi
echo "Packaged app $app"
cp CREDITS.md "$(dirname "$app")/CREDITS.md"
bash VerifyCity.command "$app"
echo "Checking the cooked Hongdae level and runtime files."
bash VerifyPlay.command --app "$app"
echo "Packaged game and route check finished in $archive"
