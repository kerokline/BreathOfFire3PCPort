#!/usr/bin/env bash
# Wave M1, unit M1-l: bundle_probe.cpp as a plain program and inside an app
# bundle (docs/macos-round.md, call 2: bof3x.app). Run by mac_m1.sh's probe
# table: bash bundle_probe.sh OUT_DIR, from the repository's root, after the
# configure (it builds SDL's static library if the launcher step did not).
set -u
out="$1"
bld=build-macos-arm64
sdl="$bld/_deps/sdl3-build/libSDL3.a"
[ -f "$sdl" ] || cmake --build "$bld" --target SDL3-static > "$out/sdl_build.log" 2>&1
fw="-framework Cocoa -framework IOKit -framework CoreVideo -framework CoreAudio -framework AudioToolbox \
    -framework CoreHaptics -framework GameController -framework ForceFeedback -framework Carbon -framework Metal \
    -framework QuartzCore -framework UniformTypeIdentifiers -framework CoreMedia -framework AVFoundation \
    -framework CoreFoundation -framework Foundation -liconv"
# shellcheck disable=SC2086
clang++ -std=c++20 -O1 -Wall -I "$bld/_deps/sdl3-src/include" tools/platform_probe/m1/bundle_probe.cpp "$sdl" $fw \
    -o "$out/bundle_probe" || { echo "does not build"; exit 0; }
app="$out/Probe.app/Contents"
mkdir -p "$app/MacOS" "$app/Resources"
cp "$out/bundle_probe" "$app/MacOS/bundle_probe"
cat > "$app/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>bundle_probe</string>
<key>CFBundleIdentifier</key><string>org.example.bundleprobe</string>
<key>CFBundlePackageType</key><string>APPL</string>
</dict></plist>
PLIST
echo "== plain program"
"$out/bundle_probe"; echo "exit $?"
echo "== inside Probe.app, started by its path"
"$app/MacOS/bundle_probe"; echo "exit $?"
echo "== inside Probe.app, started through a symbolic link to it"
ln -sf "$app/MacOS/bundle_probe" "$out/link_to_probe"
"$out/link_to_probe"; echo "exit $?"
