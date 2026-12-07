#!/usr/bin/env bash
# Build the low-memory probe and the window probe for Android (docs/IDEAS.md I75;
# docs/based-image-code-words.md) with the SDK's and the NDK's own tools, no Gradle: for
# x86_64 (the emulator) and arm64-v8a (a phone), each as a program for the shell and as
# a library inside one one-screen app. No game data.
#
#   ANDROID_HOME=/path/to/sdk bash tools/platform_probe/android_build.sh [OUT_DIR]
#
# Wants in the SDK: an NDK, build-tools, one platform; and a JDK on PATH.
# Leaves OUT_DIR/lowmem_probe.apk (both libraries) and OUT_DIR/bin/<abi>/{lowmem,window}_probe.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
out="${1:-lowmem_android}"
sdk="${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}"
ndk="${ANDROID_NDK_HOME:-$(ls -d "$sdk"/ndk/* | sort -V | tail -1)}"
bt="$(ls -d "$sdk"/build-tools/* | sort -V | tail -1)"
plat="$(ls -d "$sdk"/platforms/android-[0-9]* | sort -V | tail -1)"
tc="$(ls -d "$ndk"/toolchains/llvm/prebuilt/*/bin | head -1)"
# On Windows (Git Bash) d8 and apksigner are .bat files and there may be no zip: the
# JDK's jar adds the files then.
d8="$bt/d8"; [ -f "$d8" ] || d8="$bt/d8.bat"
apksigner="$bt/apksigner"; [ -f "$apksigner" ] || apksigner="$bt/apksigner.bat"
if command -v zip >/dev/null 2>&1; then add() { zip -q -r "$@"; }; else add() { jar --update --file "$@"; }; fi
echo "NDK $ndk"
echo "build-tools $bt"
echo "platform $plat"

rm -rf "$out"
mkdir -p "$out/obj" "$out/dex"
out="$(cd "$out" && pwd)"

for pair in x86_64:x86_64-linux-android26 arm64-v8a:aarch64-linux-android26; do
    abi="${pair%%:*}"
    triple="${pair##*:}"
    mkdir -p "$out/lib/$abi" "$out/bin/$abi"
    # 16 KB segment alignment: the library loads on a device with 16 KB pages too.
    "$tc/clang++" --target="$triple" -std=c++20 -O1 -Wall -Wextra -fPIC -shared -DBOF3X_PROBE_JNI \
        -static-libstdc++ -Wl,-z,max-page-size=16384 "$here/lowmem_probe.cpp" -o "$out/lib/$abi/liblowmem_probe.so"
    "$tc/clang++" --target="$triple" -std=c++20 -O1 -Wall -Wextra -fPIE -pie \
        -static-libstdc++ -Wl,-z,max-page-size=16384 "$here/lowmem_probe.cpp" -o "$out/bin/$abi/lowmem_probe"
    "$tc/clang++" --target="$triple" -std=c++20 -O1 -Wall -Wextra -fPIC -shared -DBOF3X_PROBE_JNI \
        -static-libstdc++ -Wl,-z,max-page-size=16384 "$here/window_probe.cpp" -o "$out/lib/$abi/libwindow_probe.so"
    "$tc/clang++" --target="$triple" -std=c++20 -O1 -Wall -Wextra -fPIE -pie \
        -static-libstdc++ -Wl,-z,max-page-size=16384 "$here/window_probe.cpp" -o "$out/bin/$abi/window_probe"
done

javac -source 8 -target 8 -Xlint:-options -cp "$plat/android.jar" -d "$out/obj" \
    "$here/android/src/org/bof3x/probe/ProbeActivity.java"
# shellcheck disable=SC2046
"$d8" --lib "$plat/android.jar" --min-api 26 --output "$out/dex" $(find "$out/obj" -name '*.class')
"$bt/aapt2" link -o "$out/base.apk" --manifest "$here/android/AndroidManifest.xml" -I "$plat/android.jar" \
    --min-sdk-version 26 --target-sdk-version 35 --version-code 1 --version-name 1
(cd "$out" && cp dex/classes.dex . && add base.apk classes.dex && add base.apk lib)
"$bt/zipalign" -f -p 4 "$out/base.apk" "$out/aligned.apk"
# A key made here and thrown away: the app is installed by adb on a test device only.
keytool -genkeypair -keystore "$out/probe.keystore" -storepass android -keypass android -alias probe \
    -keyalg RSA -keysize 2048 -validity 30 -dname "CN=bof3x probe" >/dev/null 2>&1
"$apksigner" sign --ks "$out/probe.keystore" --ks-pass pass:android --out "$out/lowmem_probe.apk" "$out/aligned.apk"
rm -f "$out/base.apk" "$out/aligned.apk" "$out/classes.dex" "$out/probe.keystore"
ls -l "$out/lowmem_probe.apk" "$out"/bin/*/lowmem_probe "$out"/bin/*/window_probe
