#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if [ ! -e build/include/obs-module.h ]; then python3 -B headers.py; fi
bundle="$PWD/build/DeckCast.plugin"
mkdir -p "$bundle/Contents/MacOS" "$bundle/Contents/Resources"
cp Info.plist "$bundle/Contents"
sips -s format png docs/icon.svg --out build/icon.png >/dev/null
icons=build/DeckCast.iconset
mkdir -p "$icons"
for size in 16 32 128 256 512; do
  sips -z "$size" "$size" build/icon.png --out "$icons/icon_${size}x${size}.png" >/dev/null
  sips -z "$((size*2))" "$((size*2))" build/icon.png --out "$icons/icon_${size}x${size}@2x.png" >/dev/null
done
iconutil -c icns "$icons" -o "$bundle/Contents/Resources/DeckCast.icns"
flags=(-std=c++17 -fobjc-arc -arch arm64 -mmacosx-version-min=14.0 -O2 -Wall -Wextra -Wno-unused-parameter -isystem build/include -framework Cocoa -framework ApplicationServices -framework AVFoundation -framework CoreText -F/Applications/OBS.app/Contents/Frameworks -framework libobs)
clang++ "${flags[@]}" -bundle -fvisibility=hidden DeckCast.mm -o "$bundle/Contents/MacOS/DeckCast"
codesign -s - --force --timestamp=none "$bundle"
codesign --verify --strict "$bundle"
if [ "${1:-}" = test ];then
  clang++ "${flags[@]}" -DTEST_DECKCAST -Wl,-rpath,/Applications/OBS.app/Contents/Frameworks DeckCast.mm -o build/check
  build/check
  clang++ -std=c++17 -isystem build/include -F/Applications/OBS.app/Contents/Frameworks -framework libobs -Wl,-rpath,/Applications/OBS.app/Contents/Frameworks HostCheck.cpp -o build/hostcheck
  for locale in en-US ko-KR ja-JP fr-FR; do
    build/hostcheck "$bundle" "$locale"
  done
fi
