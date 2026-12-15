#!/usr/bin/env bash
# Check an APK of android/build.sh (docs/android-round.md, unit N0-b): the
# ABIs android/gradle.properties names are in it, each with libSDL3.so and
# libmain.so; every LOAD segment of every library is aligned to 16 KB or more
# (llvm-readelf of the NDK); and the libraries are stored page-aligned in the
# zip (zipalign -c -P 16), so that a device with 16 KB pages loads them.
#
# An APK of the game's flavour also carries the importer's interpreter
# (tools/android_payload.py; docs/android-install-round.md, I1-i): then each
# ABI has lib/<abi>/libbof3x_python.so and no libpython of its own there,
# assets/bof3x-python/ holds payload.id, common.zip and <abi>.zip for each
# ABI, every library inside an <abi>.zip (libpython and the extension
# modules, which the app loads from its files folder) has its LOAD segments
# aligned to 16 KB as well, and assets/licenses/python/README.txt is there.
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
# check_load FILE NAME [quiet]: every LOAD segment aligned to 16 KB or more.
check_load() {
    # LOAD lines: Type Offset VirtAddr PhysAddr FileSiz MemSiz Flg Align;
    # the last field is the alignment.
    local aligns bad a
    aligns="$("$readelf" -lW "$1" | awk '$1 == "LOAD" { print $NF }' | sort -u | tr '\n' ' ')"
    bad=0
    for a in $aligns; do [ $((a)) -ge 16384 ] || bad=1; done
    if [ $bad -eq 0 ] && [ -n "$aligns" ]; then
        [ "${3:-}" = quiet ] || echo "ok: $2 LOAD alignment $aligns"
    else
        echo "FAIL: $2 LOAD alignment $aligns (wants 0x4000 or more)"
        fail=1
    fi
}
for apk in "$@"; do
    echo "== $apk ($(wc -c < "$apk") bytes)"
    tmp="$(mktemp -d)"
    unzip -q "$apk" -d "$tmp"
    python=0
    [ -f "$tmp/assets/bof3x-python/payload.id" ] && python=1
    for abi in $abis; do
        want="libSDL3.so libmain.so"
        [ $python -eq 1 ] && want="$want libbof3x_python.so"
        for lib in $want; do
            if [ ! -f "$tmp/lib/$abi/$lib" ]; then
                echo "FAIL: lib/$abi/$lib is not in the APK"
                fail=1
            fi
        done
        # Every library of lib/<abi>/, not only the two named above.
        for f in "$tmp/lib/$abi"/*.so; do
            [ -f "$f" ] || continue
            check_load "$f" "lib/$abi/$(basename "$f")"
        done
        if [ $python -eq 1 ]; then
            if ls "$tmp/lib/$abi"/libpython*.so >/dev/null 2>&1; then
                echo "FAIL: lib/$abi/ holds a libpython: it travels in assets/bof3x-python/$abi.zip alone"
                fail=1
            fi
            z="$tmp/assets/bof3x-python/$abi.zip"
            if [ ! -f "$z" ]; then
                echo "FAIL: assets/bof3x-python/$abi.zip is not in the APK"
                fail=1
                continue
            fi
            pz="$tmp/py-$abi"
            unzip -q "$z" -d "$pz"
            n=0
            while IFS= read -r f; do
                check_load "$f" "assets/bof3x-python/$abi.zip:${f#$pz/}" quiet
                n=$((n + 1))
            done < <(find "$pz" -name '*.so' | sort)
            if [ ! -f "$pz/lib/libpython3.14.so" ]; then
                echo "FAIL: assets/bof3x-python/$abi.zip has no lib/libpython3.14.so"
                fail=1
            fi
            echo "ok: assets/bof3x-python/$abi.zip: $n libraries checked"
        fi
    done
    if [ $python -eq 1 ]; then
        for f in assets/bof3x-python/common.zip assets/licenses/python/README.txt; do
            if [ -f "$tmp/$f" ]; then echo "ok: $f"; else echo "FAIL: $f is not in the APK"; fail=1; fi
        done
    fi
    rm -rf "$tmp"
    if "$zipalign" -c -P 16 4 "$apk" >/dev/null; then
        echo "ok: zipalign -c -P 16 4"
    else
        echo "FAIL: zipalign -c -P 16 4: the libraries are not stored on 16 KB pages"
        fail=1
    fi
done
exit $fail
