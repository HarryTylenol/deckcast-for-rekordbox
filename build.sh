#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if [ ! -e build/include/obs-module.h ]; then python3 -B headers.py; fi
bundle="$PWD/build/DeckCast.plugin"
mkdir -p "$bundle/Contents/MacOS" "$bundle/Contents/Resources"
cp Info.plist "$bundle/Contents"
flags=(-std=c++17 -fobjc-arc -arch arm64 -mmacosx-version-min=14.0 -O2 -Wall -Wextra -Wno-unused-parameter -isystem build/include -framework Cocoa -framework ApplicationServices -framework AVFoundation -framework CoreText -F/Applications/OBS.app/Contents/Frameworks -framework libobs)
clang++ "${flags[@]}" -bundle -fvisibility=hidden DeckCast.mm -o "$bundle/Contents/MacOS/DeckCast"
codesign -s - --force --timestamp=none "$bundle"
codesign --verify --strict "$bundle"
if [ "${1:-}" = test ];then
  clang++ "${flags[@]}" -DTEST_DECKCAST -Wl,-rpath,/Applications/OBS.app/Contents/Frameworks DeckCast.mm -o build/check
  build/check
fi
if [ "${1:-}" = test ];then
  clang++ -std=c++17 -isystem build/include -F/Applications/OBS.app/Contents/Frameworks -framework libobs -Wl,-rpath,/Applications/OBS.app/Contents/Frameworks HostCheck.cpp -o build/hostcheck
  build/hostcheck "$bundle"
fi
