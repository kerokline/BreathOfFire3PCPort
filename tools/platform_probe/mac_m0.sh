#!/usr/bin/env bash
# Wave M0 of the native macOS round on a Mac with Xcode's command-line tools
# (docs/macos-round.md section 3): GitHub's macos-15 runner, by the Probes
# workflow's macos-m0 job. No game data is read or needed.
#
#   bash tools/platform_probe/mac_m0.sh OUT_DIR
#
# Each step writes OUT_DIR/<step>.txt and goes on when it fails: a failure is
# an answer. The script ends 0 when it ran to its end.
#   machine   the runner: macOS, processor, page size, clang, SDK, CMake
#   build     M0-b: cmake --preset macos-arm64, then SDL, Dear ImGui and the
#             probes (bof3x_m0); then each library M0 leaves out, to see
#   list      M0-l: linux_tree.py --target arm64-apple-macos15 --codegen
#             --write (the list, OUT_DIR/linux_tree_macos_arm64.tsv) and --check
#   x87       M0-x: tools/probes/x87_native_probe.cpp at -O0 and -O2 against its
#             expected file
#   start     M0-s: tools/platform_probe/start_order/
#   signal    M0-c's runner half: tools/platform_probe/signal_probe.cpp
#   gpu       M0-g: the GPU probe on the runner's Metal device
set -u
root="$(cd "$(dirname "$0")/../.." && pwd)"
out="$(mkdir -p "${1:-m0_out}" && cd "${1:-m0_out}" && pwd)"
cd "$root"
py="$(command -v python3)"

{
    echo "== the machine"
    sw_vers
    uname -a
    sysctl -n machdep.cpu.brand_string hw.pagesize hw.memsize hw.ncpu
    clang++ --version
    echo "SDK $(xcrun --show-sdk-version) at $(xcrun --show-sdk-path)"
    cmake --version | head -1
    echo "ninja $(ninja --version)"
    "$py" --version
    echo "python3 3.11 or later: $("$py" -c 'import sys; print(sys.version_info >= (3, 11))')"
    command -v ffmpeg || echo "no ffmpeg on PATH"
} > "$out/machine.txt" 2>&1
cat "$out/machine.txt"

# --- M0-b ------------------------------------------------------------------------------
{
    echo "== M0-b: configure"
    t0=$(date +%s)
    cmake --preset macos-arm64 -DBOF3X_PYTHON="$py" 2>&1 | grep -vE '^-- (Looking|Performing|Check|Found)' | tail -40
    echo "configure exit ${PIPESTATUS[0]} in $(( $(date +%s) - t0 )) s"
    echo "== M0-b: build bof3x_m0 (SDL static with Metal, Dear ImGui, the generated headers, the GPU probe)"
    t0=$(date +%s)
    cmake --build build-macos-arm64 --target bof3x_m0 2>&1 | grep -E 'error|FAILED|warning: .*deployment|Linking' | head -60
    echo "build exit ${PIPESTATUS[0]} in $(( $(date +%s) - t0 )) s"
    ls -l build-macos-arm64/_deps/sdl3-build/libSDL3.a build-macos-arm64/gpu_probe 2>&1
    echo "== M0-b: SDL's object files' least version (otool -l: LC_BUILD_VERSION minos)"
    otool -l build-macos-arm64/gpu_probe 2>/dev/null | grep -A4 LC_BUILD_VERSION | grep -E 'minos|sdk'
    echo "== M0-b: the libraries wave M0 leaves out of the build, each tried (an answer, not a gate)"
    for t in bof3x_os bof3x_overlay_text rl_achievements bof3x_media; do
        if cmake --build build-macos-arm64 --target "$t" > "$out/build_$t.log" 2>&1; then
            echo "$t: builds"
        else
            echo "$t: does not build ($(grep -c 'error:' "$out/build_$t.log") error lines; first:)"
            grep -m3 'error:' "$out/build_$t.log" | sed 's/^/    /'
        fi
    done
} > "$out/build.txt" 2>&1
cat "$out/build.txt"

# --- M0-l ------------------------------------------------------------------------------
{
    jobs="$(sysctl -n hw.ncpu)"
    if git ls-files --error-unmatch analysis/linux_tree_macos_arm64.tsv > /dev/null 2>&1; then
        echo "== M0-l: --check against the list as committed"
        "$py" tools/linux_probe/linux_tree.py --target arm64-apple-macos15 --codegen --check --jobs "$jobs"
        echo "check exit $?"
    else
        echo "== M0-l: no list committed yet: --check not run"
    fi
    echo "== M0-l: linux_tree.py --target arm64-apple-macos15 --codegen --write"
    t0=$(date +%s)
    "$py" tools/linux_probe/linux_tree.py --target arm64-apple-macos15 --codegen --write --jobs "$jobs"
    echo "exit $? in $(( $(date +%s) - t0 )) s"
    cp analysis/linux_tree_macos_arm64.tsv "$out/" 2>/dev/null
    git diff --stat -- analysis/linux_tree_macos_arm64.tsv
    echo "== M0-l: each failing file's first three errors"
    while IFS=$'\t' read -r f why n; do
        case "$f" in \#*|'') continue ;; esac
        echo "-- $f ($why, $n)"
        clang++ --target=arm64-apple-macos15 -std=c++20 -c -O0 -o /dev/null -ferror-limit=0 -w -fdeclspec \
            -D__cdecl= -ffp-contract=off -fsigned-char -D__stdcall= -I src -I third_party \
            -I build-macos-arm64/gen -I build-macos-arm64/_deps/sdl3-src/include \
            -I build-macos-arm64/_deps/sdl3-build/include-revision \
            -I build-macos-arm64/_deps/rl_achievements-src/sdk/include -I build-macos-arm64/_deps/imgui-src \
            -DBOF3X_BASED=1 -DBOF3X_D3D11=0 "$f" 2>&1 | grep -E 'error:' | head -3 | sed 's/^/    /'
    done < "$out/linux_tree_macos_arm64.tsv"
} > "$out/list.txt" 2>&1
head -40 "$out/list.txt"

# --- M0-x ------------------------------------------------------------------------------
{
    echo "== M0-x: tools/probes/x87_native_probe.cpp against x87_native_probe.expected.txt"
    for o in O0 O2; do
        clang++ -std=c++20 -$o -ffp-contract=off -fsigned-char -I src tools/probes/x87_native_probe.cpp \
            -o "$out/x87_$o" || { echo "-$o: does not compile"; continue; }
        t0=$(date +%s)
        "$out/x87_$o" > "$out/x87_$o.out"
        echo "-$o: exit $? in $(( $(date +%s) - t0 )) s"
        if diff -u tools/probes/x87_native_probe.expected.txt "$out/x87_$o.out"; then
            echo "-$o: the expected file, line for line ($(wc -l < "$out/x87_$o.out") lines)"
        else
            echo "-$o: DIFFERS from the expected file"
        fi
    done
    echo "== the same at -O2 with Apple clang's defaults for the two flags (what they guard against)"
    clang++ -std=c++20 -O2 -I src tools/probes/x87_native_probe.cpp -o "$out/x87_default" &&
        "$out/x87_default" | diff -q tools/probes/x87_native_probe.expected.txt - &&
        echo "without -ffp-contract=off -fsigned-char: still the expected file" ||
        echo "without -ffp-contract=off -fsigned-char: differs (the flags matter here)"
} > "$out/x87.txt" 2>&1
cat "$out/x87.txt"

# --- M0-s ------------------------------------------------------------------------------
{
    echo "== M0-s: the start order"
    so=tools/platform_probe/start_order
    b="$out/start"
    mkdir -p "$b"
    sdl_lib=build-macos-arm64/_deps/sdl3-build/libSDL3.a
    sdl_inc="-I build-macos-arm64/_deps/sdl3-src/include"
    fw="-framework Cocoa -framework IOKit -framework CoreVideo -framework CoreAudio -framework AudioToolbox \
        -framework CoreHaptics -framework GameController -framework ForceFeedback -framework Carbon -framework Metal \
        -framework QuartzCore -framework UniformTypeIdentifiers -framework CoreMedia -framework AVFoundation \
        -framework CoreFoundation -framework Foundation -liconv"
    clang++ -std=c++20 -O1 -dynamiclib "$so/start_order_dep.cpp" -install_name @rpath/libdep.dylib -o "$b/libdep.dylib" &&
    clang++ -std=c++20 -O1 $sdl_inc "$so/start_order.cpp" "$so/start_order_other.cpp" -L"$b" -ldep -Wl,-rpath,@executable_path \
        $sdl_lib $fw -o "$b/start_static" 2>&1 | grep -v '^ld: warning: ignoring duplicate libraries' &&
    clang++ -std=c++20 -O1 -DSO_LIBRARY -dynamiclib "$so/start_order.cpp" "$so/start_order_other.cpp" -L"$b" -ldep \
        -Wl,-rpath,@loader_path -install_name @rpath/libgame.dylib -o "$b/libgame.dylib" &&
    clang++ -std=c++20 -O1 "$so/start_order_loader.cpp" -L"$b" -ldep -Wl,-rpath,@executable_path -o "$b/start_loader"
    echo "build exit $?"
    echo "-- the compiler on constructor priorities (Mach-O)"
    clang++ -std=c++20 -O1 -c $sdl_inc "$so/start_order.cpp" -o /dev/null -Wall 2>&1 | grep -i 'priorit' || echo "no warning about priorities"
    echo "-- the init sections of start_static (otool -l)"
    otool -l "$b/start_static" | grep -B1 -A3 -E 'sectname __(mod_init_func|init_offsets)' | grep -E 'sectname|size'
    echo "-- the init sections of SDL's static library: objects with one"
    for s in __mod_init_func __init_offsets; do
        echo "$s: $(otool -l "$sdl_lib" 2>/dev/null | grep -c "sectname $s") object(s)"
    done
    echo "== start_static (SDL static, libdep shared)"
    (cd "$b" && ./start_static)
    echo "== start_loader (maps the window, then dlopen libgame)"
    (cd "$b" && ./start_loader ./libgame.dylib)
    echo "== the load address: start_static spawn (call 6)"
    (cd "$b" && ./start_static spawn 2>&1 | grep -vE '^ ?[0-9]+  ')
} > "$out/start.txt" 2>&1
cat "$out/start.txt"

# --- M0-c, the runner's half --------------------------------------------------------------
{
    echo "== M0-c: tools/platform_probe/signal_probe.cpp"
    clang++ -std=c++20 -O1 -Wall tools/platform_probe/signal_probe.cpp -o "$out/signal_probe" 2>&1 | grep -E 'warning|error' | head -10
    (cd "$out" && ./signal_probe)
    echo "exit $?"
    echo "== the deprecation of ucontext's calls (the compiler's own words)"
    printf '#include <ucontext.h>\nint main(){ucontext_t c; return getcontext(&c);}\n' > "$out/uc.c"
    clang -c "$out/uc.c" -o /dev/null 2>&1 | head -5
    echo "== seam 11: Apple clang never allocates x18 (a function with 30 live values, -O2)"
    cat > "$out/x18.c" <<'EOF'
long f(long *a, long n) {
    long r[30];
    for (int i = 0; i < 30; ++i) r[i] = a[i];
    for (long k = 0; k < n; ++k)
        for (int i = 0; i < 30; ++i) r[i] = r[i] * a[(i + k) % 30] + r[(i + 1) % 30];
    long s = 0;
    for (int i = 0; i < 30; ++i) s += r[i];
    return s;
}
EOF
    clang -O2 -S "$out/x18.c" -o - | grep -cE '\b[xw]18\b' | sed 's/^/instruction lines naming x18 or w18: /'
} > "$out/signal.txt" 2>&1
cat "$out/signal.txt"

# --- M0-g ------------------------------------------------------------------------------
{
    echo "== M0-g: the GPU probe on the runner (the Metal device, if one is given)"
    mkdir -p "$out/gpu"
    if [ -x build-macos-arm64/gpu_probe ]; then
        (cd "$out" && "$root/build-macos-arm64/gpu_probe" "$out/gpu")
        echo "exit $?"
    else
        echo "no gpu_probe: the build step did not make it"
    fi
    system_profiler SPDisplaysDataType 2>/dev/null | head -20
} > "$out/gpu.txt" 2>&1
cat "$out/gpu.txt"
exit 0
