#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ "$(uname -s)" != Darwin ]]; then
    echo 'Saltor.app の作成には macOS が必要です。' >&2
    exit 1
fi
swift build -c release --product Saltor
bin="$(swift build -c release --show-bin-path)"
app="dist/Saltor.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
install -m 755 "$bin/Saltor" "$app/Contents/MacOS/Saltor"
cp Resources/Info.plist "$app/Contents/"
if [[ -n "${RELEASE_VERSION:-}" ]]; then
    [[ "$RELEASE_VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
    /usr/libexec/PlistBuddy -c "Set :CFBundleShortVersionString $RELEASE_VERSION" "$app/Contents/Info.plist"
fi
cp Resources/*.txt "$app/Contents/Resources/"
if [[ -f Resources/AppIcon.png ]]; then
    iconset="$(mktemp -d)/AppIcon.iconset"
    mkdir -p "$iconset"
    for size in 16 32 128 256 512; do
        sips -z "$size" "$size" Resources/AppIcon.png --out "$iconset/icon_${size}x${size}.png" >/dev/null
        double=$((size * 2))
        sips -z "$double" "$double" Resources/AppIcon.png --out "$iconset/icon_${size}x${size}@2x.png" >/dev/null
    done
    iconutil -c icns "$iconset" -o "$app/Contents/Resources/AppIcon.icns"
    rm -rf "$(dirname "$iconset")"
fi
plutil -lint "$app/Contents/Info.plist"
codesign --force --sign "${SIGN_IDENTITY:--}" --options runtime "$app"
codesign --verify --strict --verbose=2 "$app"
echo "作成しました: $PWD/$app"
