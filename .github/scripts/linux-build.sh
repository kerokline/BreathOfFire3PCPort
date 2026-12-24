#!/usr/bin/env bash
# The native Linux build's steps (docs/linux-round.md, group D1), one script so
# that the CI job (build.yml, job `linux`), the release (D2) and a run by hand
# do the same thing:
#
#   .github/scripts/linux-build.sh deps        the packages (apt-get; sudo when not root)
#   .github/scripts/linux-build.sh configure   cmake --preset linux-x86_64 [DXVK from $BOF3X_DXVK_LIBDIR]
#                                              [the tag from $BOF3X_VERSION_TAG]
#   .github/scripts/linux-build.sh build       cmake --build build-linux-x86_64
#   .github/scripts/linux-build.sh check       the ELFs' shape and their libraries
#   .github/scripts/linux-build.sh selftest    the checks that need no game data
#   .github/scripts/linux-build.sh tree        linux_tree.py --check (after configure)
#   .github/scripts/linux-build.sh census      fnptr_census.py --check (after build)
#   .github/scripts/linux-build.sh start       the ELF's start with no game data (after build)
#   .github/scripts/linux-build.sh versions    the tools' versions (configure prints them too)
#
# Run from the repository's root. Reads no game data and writes only under
# build-<preset>/ and $LINUX_CHECK_DIR (default build-<preset>/ci-check).
#
# BOF3X_LINUX_PRESET names another preset (linux-aarch64 on the Pi, docs/arm64-linux-round.md
# wave A2; unset, linux-x86_64): the steps then build and read build-<preset>/. `tree` reads
# aarch64's list for linux-aarch64 (build.yml's linux-aarch64 job runs it); `census` holds x86-64's
# list and is not run for another preset.
#
# The preset is linux-x86_64 (cmake/x86_64-linux.cmake, cmake/linux_target.cmake):
# clang, the based ELF linked PIE (docs/based-image-design.md; the only Linux
# ELF since docs/wide-image-stage-d.md unit WD1-l - the narrow, non-PIE ELF
# linked at 0x10000000 is no longer built), the launcher non-PIE, SDL3 shared,
# DXVK-native's two libraries built by meson at the commit
# cmake/dxvk_headers.cmake pins. The link fails on any undefined name (GNU ld
# does for an executable), so a build that ends is wave B's gate line "no
# undefined name".
set -euo pipefail

PRESET=${BOF3X_LINUX_PRESET:-linux-x86_64}
BUILD=build-$PRESET
CHECK_DIR=${LINUX_CHECK_DIR:-$BUILD/ci-check}

# What the build needs beyond the runner image (Ubuntu2404-Readme: clang 18,
# CMake 3.31, Ninja and pkg-config are there already):
#   meson, glslang-tools   DXVK-native's build and its shaders (cmake/dxvk_native.cmake)
#   ninja-build, pkgconf   named, so that the list also serves a bare 24.04
#   ccache                 the objects between runs (build.yml's cache)
#   libclang1-18           libclang for tools/fnptr_census.py (the `census` step)
#   SDL3's headers         X11 (with XTest), Wayland and libdecor, ALSA, PulseAudio,
#                          PipeWire, udev, D-Bus, DRM/GBM, EGL, Vulkan: SDL loads each
#                          at run time and compiles its driver only when the headers
#                          are there, so this list decides what a player's SDL can do
PACKAGES=(
  meson glslang-tools ninja-build pkgconf ccache libclang1-18
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev
  libxkbcommon-dev libwayland-dev libdecor-0-dev libegl-dev
  libasound2-dev libpulse-dev libpipewire-0.3-dev
  libudev-dev libdbus-1-dev libdrm-dev libgbm-dev libvulkan-dev
)

as_root() { if [ "$(id -u)" = 0 ]; then "$@"; else sudo "$@"; fi; }

deps() {
  as_root apt-get update -q
  as_root env DEBIAN_FRONTEND=noninteractive apt-get install -y -q --no-install-recommends "${PACKAGES[@]}"
}

versions() {
  command -v clang++ > /dev/null || { echo "::error::clang++ is not on PATH (cmake/x86_64-linux.cmake names clang)"; exit 1; }
  clang++ --version | head -1
  clang++ -v -E -x c++ /dev/null 2>&1 | grep -i 'selected gcc' || true
  cmake --version | head -1
  echo "ninja $(ninja --version)"
  echo "meson $(meson --version)"
  glslang --version 2>&1 | head -1 || true
  python --version
  command -v ccache > /dev/null && ccache --version | head -1 || true
}

configure() {
  versions
  local args=()
  if command -v ccache > /dev/null; then
    args+=(-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache)
  fi
  # DXVK-native built by an earlier run of this preset (build.yml caches its
  # install folder): cmake/dxvk_native.cmake links those and builds nothing.
  if [ -n "${BOF3X_DXVK_LIBDIR:-}" ]; then
    args+=("-DBOF3X_DXVK_LIBDIR=$BOF3X_DXVK_LIBDIR")
  fi
  # The release's tag for the ELF (src/version.h.in; release.yml sets it, as
  # it does for the Windows configures). Unset, CMake's default: v<numbers>.
  if [ -n "${BOF3X_VERSION_TAG:-}" ]; then
    args+=("-DBOF3X_VERSION_TAG=$BOF3X_VERSION_TAG")
  fi
  cmake --preset "$PRESET" "${args[@]}"
}

build() {
  cmake --build "$BUILD"
  command -v ccache > /dev/null && ccache --show-stats | head -12 || true
}

# The files a player's folder takes from the build (call 5 of section 6): the
# two programs and the three libraries beside them, found by RUNPATH $ORIGIN.
check() {
  local fail=0 f
  for f in bof3x bof3x-launcher libSDL3.so.0 libdxvk_d3d11.so.0 libdxvk_dxgi.so.0; do
    if [ ! -f "$BUILD/$f" ]; then echo "::error file=cmake/linux_target.cmake::$BUILD/$f is missing"; fail=1; fi
  done
  [ $fail = 0 ] || exit 1
  for f in bof3x bof3x-launcher; do
    echo "== $BUILD/$f"
    readelf -h "$BUILD/$f" | grep -E '^\s*(Class|Type|Machine):' | tee "$CHECK_DIR.hdr"
    readelf -d "$BUILD/$f" | grep -E '\((NEEDED|RUNPATH|RPATH|FLAGS_1)\)' | tee "$CHECK_DIR.dyn"
    if [ "$f" = bof3x ]; then
      # The based ELF is PIE (WC1-x): our code and statics lie where the
      # loader puts them, above 4 GB, outside the window. `start` reads where.
      if ! grep -qE 'Type:\s+DYN' "$CHECK_DIR.hdr" || ! grep -qE 'Flags:.*\bPIE\b' "$CHECK_DIR.dyn"; then
        echo "::error file=cmake/linux_target.cmake::the based $f is not a PIE executable (type DYN, FLAGS_1 PIE; above)"; fail=1
      fi
    # The launcher is non-PIE (cmake/linux_target.cmake, the -fno-pie options).
    elif ! grep -qE 'Type:\s+EXEC' "$CHECK_DIR.hdr"; then
      echo "::error file=cmake/linux_target.cmake::$f is not a non-PIE executable (above)"; fail=1
    fi
    if ! grep -qF 'Library runpath: [$ORIGIN]' "$CHECK_DIR.dyn"; then
      echo "::error file=cmake/linux_target.cmake::$f has no RUNPATH \$ORIGIN (above)"; fail=1
    fi
    local need=(libSDL3.so.0)
    [ "$f" = bof3x ] && need+=(libdxvk_d3d11.so.0 libdxvk_dxgi.so.0)
    local lib
    for lib in "${need[@]}"; do
      if ! grep -qF "Shared library: [$lib]" "$CHECK_DIR.dyn"; then
        echo "::error file=cmake/linux_target.cmake::$f does not need $lib (above)"; fail=1
      fi
      # Found beside it, not elsewhere on the system.
      if ! ldd "$BUILD/$f" | grep -E "^\s*$lib => $(cd "$BUILD" && pwd)/$lib " > /dev/null; then
        ldd "$BUILD/$f"
        echo "::error file=cmake/linux_target.cmake::$f does not load $lib from its own folder (above)"; fail=1
      fi
    done
    if ldd "$BUILD/$f" | grep 'not found'; then
      echo "::error::$f needs a library that is not found (above)"; fail=1
    fi
  done
  local first
  first=$(readelf -lW "$BUILD/bof3x" | awk '$1 == "LOAD" { print $3; exit }')
  echo "bof3x: first LOAD segment at $first"
  # PIE: its segments are offsets from the base the loader picks; the first
  # at 0 is the ELF header, where the .preinit_array entry finds the base
  # (__ehdr_start, exe_host_posix.cpp).
  if [ "$((first))" -ne 0 ]; then
    echo "::error file=cmake/linux_target.cmake::the based bof3x's first segment is at $first, not 0"; fail=1
  fi
  size "$BUILD/bof3x"
  rm -f "$CHECK_DIR.hdr" "$CHECK_DIR.dyn"
  exit $fail
}

# What runs with no game data. The ELF's own self-test (BOF3X_SELFTEST_ONLY)
# does not: it maps Capcom's image from BOF3.exe or a cache (exe_host_posix.cpp,
# step 11), and the launcher refuses a start with neither ("no game data").
selftest() {
  mkdir -p "$CHECK_DIR"
  local out
  out=$(cd "$CHECK_DIR" && pwd)
  # The drawn launcher with no window and no game (src/launcher/ui/main.cpp,
  # --check): every tab and sub-tab opened, a picture of the title page, then
  # Back and Exit, which saves the settings to --save. SDL's offscreen video
  # driver and dummy sound: no display, no device. No --game and no --ini: the
  # defaults, as on a machine with no install.
  rm -f "$out/saved.ini" "$out/title.png"
  SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy "$BUILD/bof3x-launcher" --check --save "$out/saved.ini" \
    --script "shot $out/title.png;open settings;open settings 1;open settings 2;open controls;open controls 0 1;open controls 0 2;open music;open game;open mods;open data;report jukebox;press Back;press Exit"
  test -s "$out/title.png" || { echo "::error file=src/launcher/ui/main.cpp::the launcher's check wrote no picture"; exit 1; }
  test -s "$out/saved.ini" || { echo "::error file=src/launcher/ui/main.cpp::the launcher's check saved no settings"; exit 1; }
  echo "saved.ini: $(wc -l < "$out/saved.ini") lines; title.png: $(wc -c < "$out/title.png") bytes"

  # The keyboard's SDL scancode table against SDL's own Windows table, and the
  # drawn bind capture against the Win32 capture's numbers (tools/key_host):
  # SDL's source as the build fetched it, no SDL library.
  cmake -S tools/key_host -B "$out/key-host" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DCMAKE_CXX_COMPILER=clang++ -DSDL_SRC="$(pwd)/$BUILD/_deps/sdl3-src"
  cmake --build "$out/key-host"
  "$out/key-host/key_tests"
  "$out/key-host/capture_tests"

  # Several pads read as one (tools/pad_host): SDL's virtual pads, over the
  # SDL library the build made.
  cmake -S tools/pad_host -B "$out/pad-host" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DCMAKE_CXX_COMPILER=clang++ -DSDL_SRC="$(pwd)/$BUILD/_deps/sdl3-src" -DSDL_LIB="$(pwd)/$BUILD/libSDL3.so.0"
  cmake --build "$out/pad-host"
  "$out/pad-host/pad_tests"
}

# The round's gate line "linux_tree.py --check": every .cpp under src/ but the
# Windows-only and skipped ones compiled -fsyntax-only for x86_64-linux-gnu,
# with no stand-in for a Windows header. Wider than the build, which compiles
# the lists CMake holds: it also sees a file that no list takes. Reads the
# SDL and DXVK headers the configure fetched (build*/_deps).
tree() {
  # aarch64: to an object (--codegen), where an x86 asm block with no aarch64
  # form fails; -fsyntax-only does not read the blocks (arm64-linux-round.md, A0-l).
  if [ "$PRESET" = linux-aarch64 ]; then
    python tools/linux_probe/linux_tree.py --check --target aarch64-linux-gnu --codegen --jobs "$(nproc)"
  else
    python tools/linux_probe/linux_tree.py --check --jobs "$(nproc)"
  fi
}

# The function-pointer census (docs/linux-round.md, "The banner fault and its
# class"): every call through a cast function pointer against the real
# function, by what x86-64 does with each argument. It parses the build's
# translation units with libclang, so it needs the build's generated headers:
# run it after `build`. Fails on a finding its WAITING list does not hold.
census() {
  python tools/fnptr_census.py --build "$BUILD" --check --jobs "$(nproc)"
}

# The ELF's start with no game data (docs/wide-image-stage-c.md 2.1,
# step 2): headless, with no image named, it reserves the window and the low
# fence before any initialiser, reaches Engine_Main on the placed stack, and
# stops at the first read of game data with the Fatal that names
# BOF3X_EXEIMAGE. Held: the ELF placed above 4 GB, the window's and the
# fence's lines, Engine_Main's, that Fatal as the last line, and no CRASH. A
# refused window (RefuseWindow) or fence is a different Fatal, so it fails.
start() {
  mkdir -p "$CHECK_DIR/no-game"
  local game log rc=0 fail=0
  game=$(cd "$CHECK_DIR/no-game" && pwd)
  log="$BUILD/bof3x.log"
  rm -f "$log"
  # BOF3X_LAUNCHER=1: without it the ELF hands itself to the launcher.
  env -u BOF3X_CACHE -u BOF3X_EXEIMAGE -u BOF3X_EXEFILE BOF3X_LAUNCHER=1 \
    SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy timeout 120 "$BUILD/bof3x" --game "$game" || rc=$?
  echo "bof3x exited $rc"
  test -s "$log" || { echo "::error file=src/hook/exe_host_posix.cpp::the based ELF wrote no log"; exit 1; }
  cat "$log"
  local at
  at=$(sed -nE 's/^bof3x started as process [0-9]+ \(the ELF at (0x[0-9A-Fa-f]+)\.\..*/\1/p' "$log" | head -1)
  if [ -z "$at" ] || [ "$((at))" -lt $((0x100000000)) ]; then
    echo "::error file=src/hook/exe_host_posix.cpp::the based ELF is not placed above 4 GB (at '${at}')"; fail=1
  fi
  local want
  for want in '^window: 4 GB at 0x' '^fence: the low fence ' '^Engine_Main: '; do
    grep -qE "$want" "$log" || { echo "::error file=src/hook/exe_host_posix.cpp::no line '$want' in the log"; fail=1; }
  done
  if grep -q '^CRASH' "$log"; then echo "::error file=src/hook/crash.cpp::the start crashed (above)"; fail=1; fi
  if ! tail -1 "$log" | grep -q '^FATAL: data: BOF3X_EXEIMAGE unset'; then
    echo "::error file=src/hook/exe_host_posix.cpp::the start did not stop at the first read of game data (the last line above)"; fail=1
  fi
  exit $fail
}

case "${1:-}" in
  deps) deps ;;
  versions) versions ;;
  configure) configure ;;
  build) build ;;
  check) check ;;
  selftest) selftest ;;
  tree) tree ;;
  census) census ;;
  start) start ;;
  *) echo "usage: $0 deps|versions|configure|build|check|selftest|tree|census|start" >&2; exit 2 ;;
esac
