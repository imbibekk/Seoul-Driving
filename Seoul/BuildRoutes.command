#!/bin/bash
# Build the optional Apple silicon guide beside the packaged game.
set -euo pipefail
cd "$(dirname "$0")"
folder="${1:-..}"
guide="${2:-../Field}"
bundle="$folder/Seoul Routes.app"
[[ ! -e "$bundle" ]] || { echo "Choose an empty staging folder or move the old Seoul Routes.app aside."; exit 1; }
for page in index.html Buses.html Transport.html Footways.html Locations.html map.png; do
  [[ -f "$guide/$page" ]] || { echo "Missing guide file $page"; exit 2; }
done
cache="${SWIFT_MODULE_CACHE_PATH:-$PWD/Intermediate/RoutesModules}"
mkdir -p "$cache" "$bundle/Contents/MacOS" "$bundle/Contents/Resources/Guide"
xcrun swiftc -swift-version 5 -parse-as-library -target arm64-apple-macosx14.0 -O \
  -module-cache-path "$cache" -warnings-as-errors Tools/FieldLauncher.swift -o "$bundle/Contents/MacOS/SeoulRoutes"
cp "$guide/"*.html "$bundle/Contents/Resources/Guide/"
for image in "$guide/"*.png; do
  cp -c "$image" "$bundle/Contents/Resources/Guide/" || cp "$image" "$bundle/Contents/Resources/Guide/"
done
icon="${3:-../Seoul.app}/Contents/Resources/AppIcon.icns"
if [[ -f "$icon" ]]; then cp "$icon" "$bundle/Contents/Resources/AppIcon.icns"; fi
cat > "$bundle/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleName</key><string>Seoul Routes</string>
<key>CFBundleDisplayName</key><string>Seoul Routes</string>
<key>CFBundleIdentifier</key><string>com.seouldelivery.routes</string>
<key>CFBundleExecutable</key><string>SeoulRoutes</string>
<key>CFBundleIconFile</key><string>AppIcon</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>0.46</string>
<key>CFBundleVersion</key><string>46</string>
<key>NSHighResolutionCapable</key><true/>
<key>NSPrincipalClass</key><string>NSApplication</string>
<key>LSMinimumSystemVersion</key><string>14.0</string>
</dict></plist>
PLIST
plutil -lint "$bundle/Contents/Info.plist"
codesign --sign - "$bundle"
codesign --verify --deep --strict "$bundle"
"$bundle/Contents/MacOS/SeoulRoutes" --check
