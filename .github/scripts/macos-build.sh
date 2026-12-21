#!/usr/bin/env bash
# The macOS build's steps (docs/macos-round.md, wave M3), one script for
# build.yml's job `macos`, release.yml's, and a run by hand on a Mac with
# Xcode's command-line tools, CMake, Ninja and Python 3.13:
#
#   .github/scripts/macos-build.sh configure   cmake --preset macos-arm64 [the tag from $BOF3X_VERSION_TAG]
#   .github/scripts/macos-build.sh build       bof3x and bof3x-launcher
#   .github/scripts/macos-build.sh try ZIP     the finished download, extracted and run with no game data
#
# Between build and try: tools/strip_symbols.py --macos, then
# tools/make_release.py --macos. Run from the repository's root. Reads no game data.
set -euo pipefail

BUILD=build-macos-arm64

configure() {
  sw_vers
  clang++ --version | head -1
  cmake --version | head -1
  local args=()
  if command -v ccache > /dev/null; then
    args+=(-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache)
  fi
  if [ -n "${BOF3X_VERSION_TAG:-}" ]; then args+=("-DBOF3X_VERSION_TAG=$BOF3X_VERSION_TAG"); fi
  args+=("-DBOF3X_PYTHON=$(command -v python3)")
  cmake --preset macos-arm64 "${args[@]}"
}

build() {
  cmake --build "$BUILD" --target bof3x bof3x_launcher
  if command -v ccache > /dev/null; then ccache --show-stats | head -12 || true; fi
}


# What a player gets, not the build folder: the zip extracted by macOS's own
# tool into a folder with a space in its name, its seal read, and each part of
# it started from inside the app. HOME is a folder of its own, so the default
# home is the one used, and it must hold everything that the runs wrote.
try() {
  local zip work app res mac rc fail=0
  zip="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
  work="$(mktemp -d)/a player's folder"
  mkdir -p "$work" "$work/user"
  ditto -x -k "$zip" "$work"
  ls -l "$work"
  app="$work/bof3x.app"; res="$app/Contents/Resources"; mac="$app/Contents/MacOS"
  bad() { echo "::error::$1"; fail=1; }

  codesign --verify --deep --strict --verbose=2 "$app"
  codesign -dv "$app" 2>&1 | grep -E '^(Identifier|Signature|Format)='
  plutil -lint "$app/Contents/Info.plist"

  echo "== the app's own Python: its packages, and the importer's checks"
  export PYTHONPYCACHEPREFIX="$work/pycache"
  "$res/runtime/python/bin/python3" -c '
import PIL.Image, PIL.ImageFont, PIL.features, capstone, zstandard, ctypes, hashlib, lzma, sys
assert PIL.features.check("freetype2")
next(capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32).disasm(b"\x90", 0))
assert zstandard.ZstdDecompressor().decompress(zstandard.ZstdCompressor().compress(b"bof3x")) == b"bof3x"
print(sys.version, sys.prefix)'
  "$res/runtime/python/bin/python3" "$res/runtime/tools/importer.py" check | tail -3
  unset PYTHONPYCACHEPREFIX

  # The launcher's setup step (src/launcher/ui/prepare.h): 25, no copy given;
  # 20, a copy that is not the game. The second runs the importer in the
  # app's Python. PATH is what the Finder gives a program.
  # macOS has no `timeout`: perl's alarm ends a program that hangs (exit 142).
  # The block names the program to exec: with one argument alone, `exec @ARGV`
  # gives it to a shell, and the folder's apostrophe breaks it.
  local limited=(perl -e 'alarm shift; exec { $ARGV[0] } @ARGV')
  run() { (cd "$work/user" && env -i HOME="$work/user" USER="$USER" TMPDIR="${TMPDIR:-/tmp}" PATH=/usr/bin:/bin:/usr/sbin:/sbin "$@"); }
  echo "== the setup step with no copy (25 wanted)"
  rc=0; run "${limited[@]}" 120 "$mac/bof3x-launcher" --prepare || rc=$?
  [ "$rc" = 25 ] || bad "--prepare with no copy ended $rc, not 25"
  echo "== the setup step with a copy that is not the game (20 wanted)"
  mkdir -p "$work/not the game"; echo no > "$work/not the game/readme.txt"
  rc=0; run "${limited[@]}" 120 "$mac/bof3x-launcher" --prepare "--copy=$work/not the game" || rc=$?
  [ "$rc" = 20 ] || bad "--prepare with a wrong copy ended $rc, not 20"

  # The game with no game data: to its first read of it, and exit 3 with no
  # message box (BOF3X_SELFTEST_ONLY; mac_m1.sh's step `game`).
  echo "== the game with no game data (3 wanted)"
  rc=0; run BOF3X_LAUNCHER=1 BOF3X_SELFTEST_ONLY=1 "${limited[@]}" 60 "$mac/bof3x" || rc=$?
  [ "$rc" = 3 ] || bad "the game with no data ended $rc, not 3"
  local home="$work/user/Library/Application Support/bof3x"
  cat "$home/bof3x.log" || bad "no bof3x.log in the home"
  if grep -q '^CRASH' "$home/bof3x.log"; then bad "the start crashed (above)"; fi
  grep -q '^FATAL: data: BOF3X_EXEIMAGE unset' "$home/bof3x.log" || bad "the start did not stop at the first read of game data"

  echo "== where the runs wrote: the home, and nothing in the app"
  (cd "$work/user" && find . -maxdepth 5 | head -40)
  codesign --verify --deep --strict "$app" || bad "a run changed the app: its seal is broken"
  return $fail
}

case "${1:-}" in
  configure) configure ;;
  build) build ;;
  try) try "${2:?the zip}" ;;
  *) echo "usage: $0 configure|build|try ZIP" >&2; exit 2 ;;
esac
