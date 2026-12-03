#!/usr/bin/env bash
# Build tools/platform_probe/based_start_win.cpp (the based exe's Windows start-up, tried
# outside the game: stage B, WB5c; stage C, WC0-p) and run it RUNS times. No game data. A
# DLL built with BOF3X_BASED from the shipped sources - src/hook/exe_window_win32.cpp (the
# .CRT$XCB entry), src/os/win32/addr_window.cpp, placed.cpp, memory.cpp, own_stack.cpp - and
# a thin executable that imports its one function, as bof3x.exe imports Engine_Main. The
# linker's defaults for both (ASLR, high-entropy VA), static, so nothing but the DLL lies
# beside the program.
#
#   bash tools/platform_probe/based_start_win.sh [OUT_DIR] [RUNS]
#
# The compiler is $CXX, else x86_64-w64-mingw32-clang++ (llvm-mingw). The answers:
# OUT_DIR/based_start_<n>.txt. The probe starts copies of itself (--child) for the cases
# that end a process and waits on each. Stage C's cases create hidden windows (64 x 64, off
# the screen, never shown), a Direct3D 11 device and DirectInput; each window is destroyed
# before its case returns.
#
# Then the CET forms, each run once (stage C, R7): OUT_DIR/cet-exe (the executable linked
# /CETCOMPAT, the DLL as above) and OUT_DIR/cet-both (both linked /CETCOMPAT), answers in
# OUT_DIR/based_start_cet-exe.txt and based_start_cet-both.txt. Their CET lines say NO by
# design (the bit is set); what they answer is whether the system turned user shadow
# stacks on, and what the task switch and the placed stack do then.
set -u
here="$(cd "$(dirname "$0")" && pwd)"
src="$(cd "$here/../../src" && pwd)"
out="${1:-based_start_out}"
runs="${2:-3}"
mkdir -p "$out" "$out/cet-exe" "$out/cet-both"
cxx="${CXX:-}"
[ -z "$cxx" ] && cxx="$(command -v x86_64-w64-mingw32-clang++)"

flags=(-std=c++20 -O1 -Wall -Wextra -static -I "$src")
dll_srcs=("$here/based_start_win.cpp" "$src/hook/exe_window_win32.cpp" "$src/os/win32/addr_window.cpp" "$src/os/win32/placed.cpp"
          "$src/os/win32/memory.cpp" "$src/os/win32/own_stack.cpp")
dll_libs=(-ldbghelp -ld3d11 -ldxgi -ldinput8 -ldxguid -luser32)
cet=(-Wl,-Xlink=-cetcompat)

# build_pair DIR EXE_EXTRA DLL_EXTRA: the DLL and the executable into DIR.
build_pair() {
    local dir="$1" exe_extra="$2" dll_extra="$3"
    echo "== the DLL ($dir): $cxx ${flags[*]} -DBOF3X_BASED -shared $dll_extra"
    # shellcheck disable=SC2086
    "$cxx" "${flags[@]}" -DBOF3X_BASED -shared $dll_extra -o "$dir/based_start_win.dll" "${dll_srcs[@]}" "${dll_libs[@]}" \
        -Wl,--out-implib,"$dir/libbased_start_win.dll.a" && echo "built"
    echo "== the executable ($dir): $cxx ${flags[*]} -DPROBE_EXE $exe_extra"
    # shellcheck disable=SC2086
    "$cxx" "${flags[@]}" -DPROBE_EXE $exe_extra -o "$dir/based_start_win.exe" "$here/based_start_win.cpp" \
        "$dir/libbased_start_win.dll.a" && echo "built"
}

{
    echo "== the machine"
    uname -a
    "$cxx" --version | head -1
    build_pair "$out" "" ""
    build_pair "$out/cet-exe" "${cet[*]}" ""
    build_pair "$out/cet-both" "${cet[*]}" "${cet[*]}"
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
for form in cet-exe cet-both; do
    if [ -f "$out/$form/based_start_win.exe" ] && [ -f "$out/$form/based_start_win.dll" ]; then
        {
            echo "== the $form form, one run"
            "$out/$form/based_start_win.exe"
            echo "exit status $?"
        } 2>&1 | tee "$out/based_start_$form.txt"
    fi
done
exit 0
