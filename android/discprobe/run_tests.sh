#!/usr/bin/env bash
# The tests of org.bof3x.app.Bof3xDisc on a running emulator, through the
# disc probe (android/discprobe). Made-up files only: a 700 MiB file of a
# counter pattern marked as a raw disc image at sector 16, small .cue files,
# a cooked .iso, an empty file, a text file. Never game data.
#
#   ADB=<adb> SERIAL=<serial> OUT=<folder> bash android/discprobe/run_tests.sh [PART...]
#
# OUT (outside the tree) receives the test files (OUT/files, made once,
# about 740 MB) and each part's logcat lines (OUT/logs). With no PART, every
# part runs, in this order:
#   push provmake         the files into Downloads; the provider's real.bin
#   real pipe nosize      by a granted URI: another app's provider with a
#   short fail space      real file, a pipe with and without a size, a pipe
#   cancel kill           that gives fewer bytes than its size, one whose
#                         writer ends with an error, too little free space,
#                         a cancel during the copy, the process ended during
#                         the copy and the next start's clean
#   pickbig pickcue ...   through the system's picker, driven by uiautomator
#   clean                 the test files deleted from the device
# Wants installed: discprobe.apk and discprobe-prov.apk (build.sh).
# Prints "ok:" or "FAIL:" per check, and exits 1 on any FAIL.
set -uo pipefail
# Git Bash: a Windows path for python, since adb wants MSYS_NO_PATHCONV=1.
here="$(cd "$(dirname "$0")" && { pwd -W 2>/dev/null || pwd; })"
export MSYS_NO_PATHCONV=1
export ADB="${ADB:?set ADB to adb}"
SERIAL="${SERIAL:?set SERIAL to the serial of the emulator}"
OUT="${OUT:?set OUT to a folder outside the tree}"
[ -f "$OUT/files/sha256.txt" ] || python "$here/drive.py" make "$OUT/files" || exit 1
[ $# -gt 0 ] || set -- push provmake real pipe nosize short fail space cancel kill \
    pickbig pickcue pickcase picktrack2 pickalone pickzero pickjunk picktxt pickextra picktwo pickbare pickiso \
    pickpipe pickreal clean
python -u "$here/drive.py" "$SERIAL" tests "$OUT/logs" "$OUT/files" "$@"
