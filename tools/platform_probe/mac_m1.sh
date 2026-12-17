#!/usr/bin/env bash
# Wave M1 of the native macOS round on a Mac with Xcode's command-line tools
# (docs/macos-round.md section 3, wave M1): GitHub's macos-15 runner, by the
# Probes workflow's macos-m1 job. No game data is read or needed.
#
#   bash tools/platform_probe/mac_m1.sh OUT_DIR [STEP...]
#
# The proof of every M1 unit goes through this script, and the coordinator runs
# it many times: it runs only what wave M1 changes. What wave M0 settled (the
# arithmetic probe, the start order, the signal probe, the GPU probe; mac_m0.sh)
# does not run again.
#
# Each step writes OUT_DIR/<step>.txt (and its logs) and goes on when it fails:
# a failure is an answer. The script ends 0 when it ran to its end. STEPs, run
# in this order whatever order they are given in (none given: all of them;
# `configure` is added when libs, launcher, game or list is asked without it):
#   machine    the runner: macOS, processor, clang, SDK, CMake, Python
#   configure  cmake --preset macos-arm64
#   libs       each library, built with every error (ninja -k 0): bof3x_os,
#              bof3x_overlay_text, rl_achievements, bof3x_media
#   launcher   bof3x_launcher (the player's launcher), with every error; when it
#              links, three runs that open no window (--list, an unknown
#              switch, --prepare with no copy) with BOF3X_HOME a scratch folder
#   game       bof3x (the game), with every error; when it links, its size,
#              minos, otool -L, the init section, codesign -dv, the count of
#              undefined names that are not the system's; then one run with
#              no game data, in an empty folder, BOF3X_HOME a scratch folder,
#              40 s at most: what it prints, its exit code, bof3x.log, where it
#              waited; then the same with no message box: exit 3
#   list       linux_tree.py --target arm64-apple-macos15 --codegen --write:
#              the new list (OUT_DIR/linux_tree_macos_arm64.tsv), its diff
#              against the list as committed, and each failing file's errors,
#              every one of them (OUT_DIR/errors/<file>.log)
#   census     tools/mac_census.py --check
#   probes     the wave's probes: the table M1_PROBES below
set -u
root="$(cd "$(dirname "$0")/../.." && pwd)"
out="$(mkdir -p "${1:-m1_out}" && cd "${1:-m1_out}" && pwd)"
shift || true
cd "$root"
py="$(command -v python3)"
bld=build-macos-arm64
jobs="$(sysctl -n hw.ncpu 2>/dev/null || echo 3)"

# --- the wave's probes ------------------------------------------------------------------
# One line for each probe a unit adds for wave M1: "name|source|flags". The
# source is a path from the repository's root: a .c, .cpp or .mm file is
# compiled with Apple's clang (`-std=c++20 -O1 -Wall` for C++, then the flags)
# and run in OUT_DIR/probe_<name>/ with a limit of 120 s; a .sh file is run
# with bash and that folder as its one argument. The output is
# OUT_DIR/probe_<name>.txt. Put a probe of the wave in tools/platform_probe/m1/:
# a push that changes that folder (or this script) starts no job of the Probes
# workflow; a push that changes another file under tools/platform_probe/ starts
# the low-memory and window jobs.
#   example: "page_rounding|tools/platform_probe/m1/page_rounding.cpp|"
#   example: "spawn|tools/platform_probe/m1/spawn_probe.cpp|-framework CoreFoundation"
M1_PROBES=(
"bundle|tools/platform_probe/m1/bundle_probe.sh|"
  "spawn|tools/platform_probe/m1/spawn_probe.cpp|"
  "first_init_ab|tools/platform_probe/m1/first_init_probe.cpp|tools/platform_probe/m1/first_init_other.cpp"
  "first_init_ba|tools/platform_probe/m1/first_init_other.cpp|tools/platform_probe/m1/first_init_probe.cpp"
  "os_darwin|tools/platform_probe/m1/os_darwin_probe.cpp|src/os/posix/memory.cpp src/os/posix/module.cpp src/os/posix/env.cpp src/os/posix/running.cpp src/os/posix/named_event.cpp src/os/posix/file_move.cpp src/os/posix/addr_window.cpp -lpthread"
  "stack_switch|tools/platform_probe/m1/stack_switch_probe.cpp|src/os/posix/own_stack.cpp src/os/posix/placed.cpp"
  "crash_context|tools/platform_probe/m1/crash_context_probe.cpp|-O2 -ffp-contract=off -fsigned-char"
)

all_steps="machine configure libs launcher game list census probes"
steps="${*:-$all_steps}"
want() { case " $steps " in *" $1 "*) return 0 ;; *) return 1 ;; esac; }
# libs, launcher, game and list read the configured tree (list: SDL's and Dear ImGui's headers in it).
if ! want configure && { want libs || want launcher || want game || want list; }; then steps="configure $steps"; fi
echo "mac_m1.sh: steps: $steps"

# A build of one target with every error: ninja -k 0 goes on past a failed
# object, so the log holds each object's errors, not the first object's.
build_all_errors() {   # target log
    local t0 rc
    t0=$(date +%s)
    cmake --build "$bld" --target "$1" -- -k 0 > "$2" 2>&1
    rc=$?
    echo "$1: exit $rc in $(( $(date +%s) - t0 )) s; $(grep -c 'error:' "$2") error lines, \
$(grep -cE '^FAILED: ' "$2") failed steps"
    if [ $rc -ne 0 ]; then
        grep -E '^FAILED: ' "$2" | sed -E 's/^FAILED: /    failed: /' | head -40
        grep -E 'error:' "$2" | sed 's/^/    /'
    fi
}

# A program run under a limit: macOS has no `timeout`, so perl's alarm ends one
# that hangs (exit 142: SIGALRM).
limited() {   # seconds program args...
    local s="$1"; shift
    perl -e 'alarm shift; exec @ARGV' "$s" "$@"
}

# --- machine ----------------------------------------------------------------------------
if want machine; then
{
    echo "== the machine"
    sw_vers
    uname -mr
    sysctl -n machdep.cpu.brand_string hw.pagesize hw.ncpu
    clang++ --version | head -1
    echo "SDK $(xcrun --show-sdk-version) at $(xcrun --show-sdk-path)"
    cmake --version | head -1
    echo "ninja $(ninja --version)"
    "$py" --version
    echo "commit $(git rev-parse --short HEAD) ($(git log -1 --format=%s | cut -c1-80))"
} > "$out/machine.txt" 2>&1
cat "$out/machine.txt"
fi

# --- configure --------------------------------------------------------------------------
if want configure; then
{
    echo "== configure: cmake --preset macos-arm64"
    t0=$(date +%s)
    cmake --preset macos-arm64 -DBOF3X_PYTHON="$py" > "$out/configure.log" 2>&1
    echo "configure exit $? in $(( $(date +%s) - t0 )) s"
    grep -E 'bof3x|CMake Error|CMake Warning|error' "$out/configure.log" | head -40
} > "$out/configure.txt" 2>&1
cat "$out/configure.txt"
fi

# --- libs -------------------------------------------------------------------------------
if want libs; then
{
    echo "== the libraries, each built with every error (cmake --build --target T -- -k 0)"
    for t in bof3x_os bof3x_overlay_text rl_achievements bof3x_media; do
        build_all_errors "$t" "$out/build_$t.log"
    done
} > "$out/libs.txt" 2>&1
cat "$out/libs.txt"
fi

# --- launcher ---------------------------------------------------------------------------
if want launcher; then
{
    echo "== the player's launcher: bof3x_launcher, with every error (-k 0)"
    build_all_errors bof3x_launcher "$out/build_bof3x_launcher.log"
    echo "-- the launcher's objects (src/launcher and its other sources) that compiled"
    find "$bld/CMakeFiles/bof3x_launcher.dir" -name '*.o' 2>/dev/null | wc -l | sed 's/^ */    /'
    if [ -x "$bld/bof3x-launcher" ]; then
        echo "-- linked: $bld/bof3x-launcher"
        ls -l "$bld/bof3x-launcher"
        otool -l "$bld/bof3x-launcher" | grep -A4 LC_BUILD_VERSION | grep -E 'minos|sdk'
        echo "-- its libraries (otool -L)"
        otool -L "$bld/bof3x-launcher" | sed 's/^/    /'
        ls -l "$bld"/*.tsv 2>&1
        # Three runs that open no window (src/launcher/ui/main.cpp): --list
        # shows bof3x.ini; an unknown switch is refused with the usage;
        # --prepare with no copy finds the importer and its Python and stops.
        lh="$out/launcher_home"; rm -rf "$lh"; mkdir -p "$lh"
        for args in "--list" "--no-such-switch" "--prepare"; do
            echo "-- bof3x-launcher $args (BOF3X_HOME=$lh, 120 s at most)"
            # shellcheck disable=SC2086
            (cd "$lh" && BOF3X_HOME="$lh" limited 120 "$root/$bld/bof3x-launcher" $args) 2>&1 | head -60 | sed 's/^/    /'
            echo "    exit ${PIPESTATUS[0]}"
        done
        echo "-- what the runs left in the home"
        (cd "$lh" && find . -maxdepth 2 | head -30)
    else
        echo "-- not linked"
    fi
} > "$out/launcher.txt" 2>&1
cat "$out/launcher.txt"
fi

# --- game -------------------------------------------------------------------------------
if want game; then
{
    echo "== the game: bof3x, with every error (-k 0)"
    build_all_errors bof3x "$out/build_bof3x.log"
    echo "-- the game's objects that compiled"
    find "$bld/CMakeFiles/bof3x.dir" -name '*.o' 2>/dev/null | wc -l | sed 's/^ */    /'
    g="$bld/bof3x"
    if [ -x "$g" ]; then
        echo "-- linked: $g"
        ls -l "$g"
        otool -l "$g" | grep -A4 LC_BUILD_VERSION | grep -E 'minos|sdk'
        echo "-- its libraries (otool -L)"
        otool -L "$g" | sed 's/^/    /'
        echo "-- the init section (otool -l) and its first entries (otool -s)"
        otool -l "$g" | grep -B1 -A3 -E 'sectname __(init_offsets|mod_init_func)' | grep -E 'sectname|addr|size'
        otool -s __TEXT __init_offsets "$g" 2>/dev/null | head -4
        echo "-- the start's first initialiser (nm: PreInitFirst)"
        nm "$g" | grep -E 'PreInitFirst' | sed 's/^/    /'
        echo "-- codesign -dv"
        codesign -dv "$g" 2>&1 | sed 's/^/    /'
        # Every library the program names is the system's (otool -L above: SDL and ours are
        # static), so a name nm shows "(from <library>)" is the system's; what is left is not.
        echo "-- undefined names that are not the system's (nm -um, less each \"(from <library>)\")"
        nm -um "$g" | grep -v ' (from ' > "$out/game_undefined.txt"
        echo "    $(wc -l < "$out/game_undefined.txt" | tr -d ' ') (OUT/game_undefined.txt)"
        head -20 "$out/game_undefined.txt" | sed 's/^/    /'
        # One run with no game data: the window's map and the start-order
        # check pass, then the start stops by name for the missing install.
        gr="$out/game_run"; rm -rf "$gr"; mkdir -p "$gr/cwd" "$gr/home"
        echo "-- bof3x with no game data (cwd an empty folder, BOF3X_HOME=$gr/home, 40 s at most)"
        # A copy of the game alone: with bof3x-launcher beside it, a game that
        # no launcher started hands over to it and ends 0 (run 50062142153),
        # as on every system.
        mkdir -p "$gr/alone"; cp "$root/$g" "$gr/alone/bof3x"
        # The stop shows its message box, which waits for a click that no one
        # makes here: `sample` writes the stacks after 15 s, so the wait is
        # seen to be the box's, and SIGALRM ends the run.
        (cd "$gr/cwd" && BOF3X_HOME="$gr/home" limited 40 "$gr/alone/bof3x") > "$gr/output.txt" 2>&1 &
        sleep 15
        gp="$(pgrep -x "$(basename "$g")" | head -1)"
        if [ -n "$gp" ]; then sample "$gp" 2 -file "$gr/sample.txt" > /dev/null 2>&1; fi
        wait $!
        echo "    exit $? (142: it waited, and the limit ended it)"
        if [ -f "$gr/sample.txt" ]; then
            echo "    where it waited: the main thread's frames (game_run/sample.txt holds all)"
            grep -E 'ShowMessage|MessageBox|NSAlert|runModal|Fatal|EngineMain|Engine_Main' "$gr/sample.txt" | head -12 | sed 's/^/    /'
        else
            echo "    it had ended before 15 s: no sample"
        fi
        # The same stop with no box (BOF3X_SELFTEST_ONLY, log.cpp Fatal): exit 3.
        mkdir -p "$gr/home2"
        (cd "$gr/cwd" && BOF3X_SELFTEST_ONLY=1 BOF3X_HOME="$gr/home2" limited 60 "$gr/alone/bof3x") > "$gr/output2.txt" 2>&1
        echo "    with no message box: exit $? (3 wanted)"
        tail -1 "$gr/output2.txt" | cut -c1-200 | sed 's/^/    /'
        rm -rf "$gr/alone"   # 17 MB, not for the artifact
        head -80 "$gr/output.txt" | sed 's/^/    /'
        echo "-- bof3x.log"
        if [ -f "$gr/home/bof3x.log" ]; then
            cp "$gr/home/bof3x.log" "$out/game_bof3x.log"
            head -80 "$gr/home/bof3x.log" | sed 's/^/    /'
        else
            echo "    none in the home; what the run left:"
            (cd "$gr" && find . | head -30 | sed 's/^/    /')
        fi
    else
        echo "-- not linked"
    fi
} > "$out/game.txt" 2>&1
cat "$out/game.txt"
fi

# --- list -------------------------------------------------------------------------------
if want list; then
{
    work="$out/list_work"
    echo "== linux_tree.py --target arm64-apple-macos15 --codegen --write"
    t0=$(date +%s)
    "$py" tools/linux_probe/linux_tree.py --target arm64-apple-macos15 --codegen --write --jobs "$jobs" --work "$work"
    echo "exit $? in $(( $(date +%s) - t0 )) s"
    cp analysis/linux_tree_macos_arm64.tsv "$out/" 2>/dev/null
    echo "== the new list against the list as committed (git diff)"
    git diff --no-color -- analysis/linux_tree_macos_arm64.tsv | grep -E '^[+-][^+-]' || echo "no row moved"
    echo "== each failing file's errors, every one (OUT_DIR/errors/<file>.log holds the compiler's whole text)"
    mkdir -p "$out/errors"
    inc="-I src -I third_party -I $work/gen -I $bld/_deps/sdl3-src/include -I $bld/_deps/sdl3-build/include-revision \
-I $bld/_deps/rl_achievements-src/sdk/include -I $bld/_deps/imgui-src"
    while IFS=$'\t' read -r f why n; do
        case "$f" in \#*|'') continue ;; esac
        log="$out/errors/$(echo "$f" | tr '/' '_').log"
        # linux_tree.py's compile for this target (its clang() and main()), with no error limit
        # shellcheck disable=SC2086
        clang++ --target=arm64-apple-macos15 -std=c++20 -c -O0 -o /dev/null -ferror-limit=0 -w -fdeclspec \
            -D__cdecl= -ffp-contract=off -fsigned-char -D__stdcall= $inc -DBOF3X_BASED=1 -DBOF3X_D3D11=0 \
            "$f" > "$log" 2>&1
        echo "-- $f ($why, $n)"
        grep -E 'error:' "$log" | sed 's/^/    /'
    done < "$out/linux_tree_macos_arm64.tsv"
} > "$out/list.txt" 2>&1
head -80 "$out/list.txt"
fi

# --- census -----------------------------------------------------------------------------
if want census; then
{
    echo "== tools/mac_census.py --check"
    "$py" tools/mac_census.py --check
    echo "exit $?"
} > "$out/census.txt" 2>&1
cat "$out/census.txt"
fi

# --- probes -----------------------------------------------------------------------------
if want probes; then
{
    echo "== the wave's probes (M1_PROBES in this script): ${#M1_PROBES[@]}"
    for line in ${M1_PROBES[@]+"${M1_PROBES[@]}"}; do
        name="${line%%|*}"; rest="${line#*|}"
        src="${rest%%|*}"; flags="${rest#*|}"
        [ "$flags" = "$rest" ] && flags=""
        d="$out/probe_$name"
        mkdir -p "$d"
        {
            echo "== probe $name: $src $flags"
            case "$src" in
                *.sh)
                    bash "$src" "$d"
                    echo "exit $?" ;;
                *.c|*.cpp|*.mm)
                    case "$src" in *.c) cc="clang -std=c17" ;; *) cc="clang++ -std=c++20" ;; esac
                    # shellcheck disable=SC2086
                    if $cc -O1 -Wall -I src "$src" $flags -o "$d/probe" 2>&1; then
                        # macOS has no `timeout`: perl's alarm ends a probe that hangs
                        (cd "$d" && perl -e 'alarm shift; exec @ARGV' 120 ./probe)
                        echo "exit $?"
                    else
                        echo "does not compile"
                    fi ;;
                *)
                    echo "not a .c, .cpp, .mm or .sh file: not run" ;;
            esac
        } > "$out/probe_$name.txt" 2>&1
        cat "$out/probe_$name.txt"
    done
} > "$out/probes.txt" 2>&1
cat "$out/probes.txt"
fi
exit 0
