#!/usr/bin/env bash
# Check an APK of android/build.sh (docs/android-round.md, unit N0-b): the
# ABIs android/gradle.properties names are in it, each with libSDL3.so and
# libmain.so; every LOAD segment of every library is aligned to 16 KB or more
# (llvm-readelf of the NDK); and the libraries are stored page-aligned in the
# zip (zipalign -c -P 16), so that a device with 16 KB pages loads them.
#
#   ANDROID_HOME=/path/to/sdk bash android/check_apk.sh APK...
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
sdk="${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}"
prop() { sed -nE "s/^bof3x\.$1=(.*)$/\1/p" "$here/gradle.properties" | tr -d '\r'; }
ndk="$sdk/ndk/$(prop ndkVersion)"
readelf="$(ls "$ndk"/toolchains/llvm/prebuilt/*/bin/llvm-readelf* | head -1)"
zipalign="$sdk/build-tools/$(prop buildTools)/zipalign"
[ -x "$zipalign" ] || zipalign="$zipalign.exe"
abis="$(prop abis | tr ',' ' ')"
[ $# -gt 0 ] || { echo "usage: check_apk.sh APK..." >&2; exit 2; }

fail=0
for apk in "$@"; do
    echo "== $apk ($(wc -c < "$apk") bytes)"
    tmp="$(mktemp -d)"
    unzip -q "$apk" -d "$tmp"
    for abi in $abis; do
        for lib in libSDL3.so libmain.so; do
            f="$tmp/lib/$abi/$lib"
            if [ ! -f "$f" ]; then
                echo "FAIL: lib/$abi/$lib is not in the APK"
                fail=1
                continue
            fi
            # LOAD lines: Type Offset VirtAddr PhysAddr FileSiz MemSiz Flg Align;
            # the last field is the alignment.
            aligns="$("$readelf" -lW "$f" | awk '$1 == "LOAD" { print $NF }' | sort -u | tr '\n' ' ')"
            bad=0
            for a in $aligns; do [ $((a)) -ge 16384 ] || bad=1; done
            if [ $bad -eq 0 ] && [ -n "$aligns" ]; then
                echo "ok: lib/$abi/$lib LOAD alignment $aligns"
            else
                echo "FAIL: lib/$abi/$lib LOAD alignment $aligns (wants 0x4000 or more)"
                fail=1
            fi
        done
    done
    rm -rf "$tmp"
    if "$zipalign" -c -P 16 4 "$apk" >/dev/null; then
        echo "ok: zipalign -c -P 16 4"
    else
        echo "FAIL: zipalign -c -P 16 4: the libraries are not stored on 16 KB pages"
        fail=1
    fi
done
exit $fail
