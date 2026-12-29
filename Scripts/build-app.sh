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
cp Resources/*.txt "$app/Contents/Resources/"
plutil -lint "$app/Contents/Info.plist"
codesign --force --sign "${SIGN_IDENTITY:--}" --options runtime "$app"
codesign --verify --strict --verbose=2 "$app"
echo "作成しました: $PWD/$app"
