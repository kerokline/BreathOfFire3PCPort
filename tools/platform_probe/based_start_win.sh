#!/usr/bin/env bash
# Build tools/platform_probe/based_start_win.cpp (the based exe's Windows start-up, tried
# outside the game: stage B, WB5c) and run it RUNS times. No game data. A DLL built with
# BOF3X_BASED from the shipped sources - src/hook/exe_window_win32.cpp (the .CRT$XCB
# entry), src/os/win32/addr_window.cpp, placed.cpp, memory.cpp, own_stack.cpp - and a thin executable that
# imports its one function, as bof3x.exe imports Engine_Main. The linker's defaults for
# both (ASLR, high-entropy VA), static, so nothing but the DLL lies beside the program.
#
#   bash tools/platform_probe/based_start_win.sh [OUT_DIR] [RUNS]
#
# The compiler is $CXX, else x86_64-w64-mingw32-clang++ (llvm-mingw). The answers:
# OUT_DIR/based_start_<n>.txt. The probe starts copies of itself (--child) for the cases
# that end a process and waits on each.
set -u
here="$(cd "$(dirname "$0")" && pwd)"
src="$(cd "$here/../../src" && pwd)"
out="${1:-based_start_out}"
runs="${2:-3}"
mkdir -p "$out"
cxx="${CXX:-}"
[ -z "$cxx" ] && cxx="$(command -v x86_64-w64-mingw32-clang++)"

flags=(-std=c++20 -O1 -Wall -Wextra -static -I "$src")
{
    echo "== the machine"
    uname -a
    "$cxx" --version | head -1
    echo "== the DLL: $cxx ${flags[*]} -DBOF3X_BASED -shared"
    "$cxx" "${flags[@]}" -DBOF3X_BASED -shared -o "$out/based_start_win.dll" \
        "$here/based_start_win.cpp" "$src/hook/exe_window_win32.cpp" "$src/os/win32/addr_window.cpp" "$src/os/win32/placed.cpp" \
        "$src/os/win32/memory.cpp" "$src/os/win32/own_stack.cpp" -ldbghelp \
        -Wl,--out-implib,"$out/libbased_start_win.dll.a" && echo "built"
    echo "== the executable: $cxx ${flags[*]} -DPROBE_EXE"
    "$cxx" "${flags[@]}" -DPROBE_EXE -o "$out/based_start_win.exe" "$here/based_start_win.cpp" \
        "$out/libbased_start_win.dll.a" && echo "built"
} 2>&1 | tee "$out/build.txt"

if [ -f "$out/based_start_win.exe" ] && [ -f "$out/based_start_win.dll" ]; then
    for n in $(seq 1 "$runs"); do
        {
            echo "== run $n"
            "$out/based_start_win.exe"
            echo "exit status $?"
        } 2>&1 | tee "$out/based_start_$n.txt"
    done
fi
exit 0
