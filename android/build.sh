#!/usr/bin/env bash
# Build the Android APKs (docs/android-round.md, unit N0-b) with SDL's own
# Gradle wrapper. No game code and no game data are in them.
#
#   ANDROID_HOME=/path/to/sdk bash android/build.sh [--sdl DIR] [GRADLE TASK...]
#
# The default task is assembleDebug: both flavours (empty, gpuPadProbe), both
# ABIs, signed with the debug key of the machine (~/.android/debug.keystore,
# which the Android Gradle plugin makes on first use). The APKs land in
# build-android/gradle/app/outputs/apk/<flavour>/debug/. assembleDebug also
# builds the save door's test caller (android/doorcaller), a separate APK in
# build-android/gradle/doorcaller/outputs/apk/debug/; assembleGameRelease does
# not.
#
# SDL: the tag CMakeLists.txt pins (its "GIT_TAG release-N.N.N" line, as
# build.yml reads it). --sdl DIR (or BOF3X_SDL_DIR) names a tree of that tag
# already on the machine, for example a desktop build's build/_deps/sdl3-src;
# without it the tag is cloned once into build-android/sdl3-<tag>. Gradle
# compiles SDL's Java from that tree, CMake builds libSDL3.so from it
# (FETCHCONTENT_SOURCE_DIR_SDL3), and the Gradle wrapper run is the tree's
# android-project/gradlew, so Gradle's version and the Android Gradle plugin's
# (android/build.gradle) are SDL's too.
#
# The game's flavour also carries python.org's CPython and the importer
# (tools/android_payload.py, docs/android-install-round.md I1-i): its
# downloads are kept in build-android/python/downloads, so a second build
# needs no network.
#
# Wants: ANDROID_HOME with the platform, build-tools and NDK that
# android/gradle.properties names; a JDK 17 or later; CMake 3.25 or later and
# Ninja on PATH; git (without --sdl); Python 3.11 or later (python3 or
# python, or BOF3X_PYTHON).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/.." && pwd)"

sdl="${BOF3X_SDL_DIR:-}"
if [ "${1:-}" = "--sdl" ]; then
    sdl="${2:?--sdl wants a directory}"
    shift 2
fi
[ $# -gt 0 ] || set -- assembleDebug

: "${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}"
export ANDROID_HOME

ver="$(sed -nE 's/^set\(BOF3X_SDL_VERSION[[:space:]]+([0-9.]+)\)/\1/p' "$root/cmake/deps_versions.cmake" | head -1)"
[ -n "$ver" ] || { echo "Fatal: cmake/deps_versions.cmake has no BOF3X_SDL_VERSION" >&2; exit 1; }
tag="release-$ver"

if [ -z "$sdl" ]; then
    sdl="$root/build-android/sdl3-$tag"
    if [ ! -f "$sdl/include/SDL3/SDL_version.h" ]; then
        rm -rf "$sdl"
        mkdir -p "$root/build-android"
        # Tried again when the site is busy; git leaves no folder behind a clone that failed.
        for wait in 5 15 45 0; do
            git clone --quiet --depth 1 --branch "$tag" https://github.com/libsdl-org/SDL.git "$sdl" && break
            [ "$wait" != 0 ] || { echo "Fatal: could not clone SDL $tag" >&2; exit 1; }
            echo "SDL's clone failed; next try in $wait s" >&2
            sleep "$wait"
        done
    fi
fi
sdl="$(cd "$sdl" && pwd)"
have="release-$(sed -nE 's/^#define SDL_(MAJOR|MINOR|MICRO)_VERSION +([0-9]+).*/\2/p' "$sdl/include/SDL3/SDL_version.h" | paste -sd.)"
if [ "$have" != "$tag" ]; then
    echo "Fatal: the SDL tree at $sdl is $have; CMakeLists.txt pins $tag" >&2
    exit 1
fi

# Git Bash on Windows: SDL's gradlew is checked out with CRLF there, so the
# .bat wrapper runs, and Gradle is given Windows paths.
gradlew="$sdl/android-project/gradlew"
sdl_arg="$sdl"
proj="$here"
cache="$root/build-android/gradle-project-cache"
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        gradlew="$sdl/android-project/gradlew.bat"
        sdl_arg="$(cygpath -m "$sdl")"
        proj="$(cygpath -m "$here")"
        cache="$(cygpath -m "$cache")"
        # Given to Gradle as a Windows path: MSYS_NO_PATHCONV=1 (which adb
        # needs) would otherwise hand the JVM a /c/... path it cannot read.
        ANDROID_HOME="$(cygpath -m "$ANDROID_HOME")"
        ;;
esac
# The host's Python for tools/android_payload.py (the game's flavour carries
# the importer and its interpreter; android/app/build.gradle runs it):
# BOF3X_PYTHON, else python3 when it runs, else python. 3.11 or later.
py="${BOF3X_PYTHON:-}"
if [ -z "$py" ]; then
    for c in python3 python; do
        if "$c" -c 'import sys; sys.exit(0 if sys.version_info >= (3, 11) else 1)' >/dev/null 2>&1; then py="$c"; break; fi
    done
fi
[ -n "$py" ] || { echo "Fatal: no Python 3.11 or later as python3 or python (set BOF3X_PYTHON)" >&2; exit 1; }
echo "SDL $tag at $sdl"
echo "Python for the payload: $py ($("$py" -c 'import sys; print(sys.version.split()[0])'))"
echo "Gradle wrapper $gradlew"
"$gradlew" --no-daemon -p "$proj" --project-cache-dir "$cache" "-Pbof3x.sdlDir=$sdl_arg" "-Pbof3x.python=$py" "$@"
