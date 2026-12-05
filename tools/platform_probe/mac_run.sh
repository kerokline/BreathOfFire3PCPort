#!/usr/bin/env bash
# Build tools/platform_probe/lowmem_probe.cpp for macOS in each link form that IDEAS I73
# asks about, and run each: for x86-64 (on an Apple silicon Mac, under Rosetta) and for
# ARM64. No game data. The answers are the text; a form that does not link, does not start
# or fails a counted line is an answer too, so this script ends 0 when it ran to its end.
#
#   bash tools/platform_probe/mac_run.sh [OUT_DIR]
#
# Forms:
#   def     the linker's defaults: __PAGEZERO covers the low 4 GB
#   pz4g    __PAGEZERO asked for by size, at the default 4 GB: shows the option alone is harmless
#   pz2g    __PAGEZERO of 2 GB
#   pz      __PAGEZERO shrunk to 16 KB
#   pzlow   the same, and this file's code linked at 0x10000000 (as the narrow Linux ELF was, before stage D)
#   nopie   pzlow without PIE, so the code stays at 0x10000000 (x86-64 only is expected to link)
#
# Then tools/platform_probe/window_probe.cpp (the based image's 4 GB window,
# docs/based-image-code-words.md) for each processor, linked with the defaults only: the
# based image asks nothing of the link. Its answers go to OUT_DIR/window_<arch>.txt.
set -u
here="$(cd "$(dirname "$0")" && pwd)"
out="${1:-lowmem_out}"
mkdir -p "$out"
src="$here/lowmem_probe.cpp"

{
    echo "== the machine"
    sw_vers
    uname -a
    sysctl -n machdep.cpu.brand_string
    clang++ --version | head -2
} 2>&1 | tee "$out/machine.txt"

archs="x86_64"
[ "$(uname -m)" = "arm64" ] && archs="arm64 x86_64"

for arch in $archs; do
    for form in def pz4g pz2g pz pzlow nopie; do
        case "$form" in
            def) flags="" ;;
            pz4g) flags="-Wl,-pagezero_size,0x100000000" ;;
            pz2g) flags="-Wl,-pagezero_size,0x80000000" ;;
            pz) flags="-Wl,-pagezero_size,0x4000" ;;
            pzlow) flags="-Wl,-pagezero_size,0x4000 -Wl,-image_base,0x10000000" ;;
            nopie) flags="-Wl,-pagezero_size,0x4000 -Wl,-image_base,0x10000000 -Wl,-no_pie" ;;
        esac
        bin="$out/lowmem_${arch}_${form}"
        log="$out/${arch}_${form}.txt"
        {
            echo
            echo "== $arch $form: clang++ -arch $arch $flags"
            # shellcheck disable=SC2086
            if clang++ -arch "$arch" -std=c++20 -O1 -Wall -Wextra $flags "$src" -o "$bin" 2>&1; then
                echo "linked. __PAGEZERO as the linker wrote it:"
                otool -l "$bin" | grep -A4 'segname __PAGEZERO' | grep -E 'segname|vmaddr|vmsize'
                "$bin"
                echo "exit status $?"
            else
                echo "did not link"
            fi
        } 2>&1 | tee "$log"
    done
done

for arch in $archs; do
    bin="$out/window_probe_${arch}"
    {
        echo
        echo "== $arch window probe: clang++ -arch $arch (the linker's defaults)"
        if clang++ -arch "$arch" -std=c++20 -O1 -Wall -Wextra "$here/window_probe.cpp" -o "$bin" 2>&1; then
            "$bin"
            echo "exit status $?"
        else
            echo "did not link"
        fi
    } 2>&1 | tee "$out/window_${arch}.txt"
done
exit 0
