#!/usr/bin/env bash
# Build tools/platform_probe/window_probe_win.cpp (the window probe's Windows form,
# docs/platform-probes.md 6) for x86-64 Windows with the linker's defaults (ASLR,
# high-entropy VA) and run it RUNS times. No game data. The answers are the text; a
# failed case is an answer too, so this script ends 0 when it ran to its end.
#
#   bash tools/platform_probe/win_run.sh [OUT_DIR] [RUNS]
#
# The compiler is $CXX, else x86_64-w64-mingw32-clang++ (llvm-mingw, the desktop's), else
# g++ (the MinGW-w64 GCC on GitHub's Windows runners). Static, so the program needs no
# toolchain DLL beside it. Answers: OUT_DIR/machine.txt and OUT_DIR/window_win_<n>.txt.
# The probe starts copies of itself (--child) for the cases that may end a process and
# waits on each; none outlives it.
set -u
here="$(cd "$(dirname "$0")" && pwd)"
out="${1:-window_out}"
runs="${2:-3}"
mkdir -p "$out"
cxx="${CXX:-}"
[ -z "$cxx" ] && cxx="$(command -v x86_64-w64-mingw32-clang++ || command -v g++)"

{
    echo "== the machine"
    uname -a
    "$cxx" --version | head -1
} 2>&1 | tee "$out/machine.txt"

bin="$out/window_probe_win.exe"
{
    echo
    echo "== window probe: $cxx -std=c++20 -O1 -static (the linker's defaults)"
    if "$cxx" -std=c++20 -O1 -Wall -Wextra -static "$here/window_probe_win.cpp" -lpsapi -o "$bin" 2>&1; then
        echo "built"
    else
        echo "did not build"
    fi
} 2>&1 | tee -a "$out/machine.txt"

if [ -f "$bin" ]; then
    for n in $(seq 1 "$runs"); do
        {
            echo "== run $n"
            "$bin"
            echo "exit status $?"
        } 2>&1 | tee "$out/window_win_$n.txt"
    done
fi
exit 0
