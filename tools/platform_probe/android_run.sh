#!/usr/bin/env bash
# Run the low-memory probe and the window probe on the Android device adb sees (an
# emulator in CI, or a phone with USB debugging): as programs from the shell, then inside
# the app's process, twice (the app runs both; the window probe's log lines are
# prefixed "window-").
# No game data. The answers are the text; this script ends 0 when it ran to its end.
#
#   bash tools/platform_probe/android_run.sh BUILD_DIR [OUT_DIR]
#
# BUILD_DIR is android_build.sh's output.
set -u
build="${1:?the folder android_build.sh wrote}"
out="${2:-$build/answers}"
mkdir -p "$out"

abi="$(adb shell getprop ro.product.cpu.abi | tr -d '\r')"
{
    echo "== the device"
    echo "Android $(adb shell getprop ro.build.version.release | tr -d '\r'), API $(adb shell getprop ro.build.version.sdk | tr -d '\r'), $abi"
    echo "model $(adb shell getprop ro.product.model | tr -d '\r')"
    echo "page size $(adb shell getconf PAGE_SIZE | tr -d '\r')"
    echo "kernel $(adb shell uname -r | tr -d '\r')"
} 2>&1 | tee "$out/device.txt"

{
    echo
    echo "== a program from the shell ($abi)"
    adb push "$build/bin/$abi/lowmem_probe" /data/local/tmp/lowmem_probe >/dev/null
    adb shell chmod 755 /data/local/tmp/lowmem_probe
    adb shell '/data/local/tmp/lowmem_probe; echo "exit status $?"' | tr -d '\r'
} 2>&1 | tee "$out/shell.txt"

{
    echo
    echo "== the window probe, a program from the shell ($abi)"
    adb push "$build/bin/$abi/window_probe" /data/local/tmp/window_probe >/dev/null
    adb shell chmod 755 /data/local/tmp/window_probe
    adb shell '/data/local/tmp/window_probe; echo "exit status $?"' | tr -d '\r'
} 2>&1 | tee "$out/window_shell.txt"

adb install -r "$build/lowmem_probe.apk" 2>&1 | tee "$out/install.txt"
for run in 1 2; do
    {
        echo
        echo "== inside the app's process, start $run"
        adb shell am force-stop org.bof3x.probe
        adb logcat -c
        adb shell am start -W -n org.bof3x.probe/.ProbeActivity | tr -d '\r'
        done_seen=no
        for _ in $(seq 1 45); do
            if adb logcat -d -s BOF3XPROBE:I | grep -q PROBE-DONE; then
                done_seen=yes
                break
            fi
            sleep 2
        done
        adb logcat -d -v raw -s BOF3XPROBE:I | tr -d '\r'
        if [ "$done_seen" = no ]; then
            echo "the app did not finish; the log's last lines about it:"
            adb logcat -d -v brief | grep -iE 'bof3x|AndroidRuntime|DEBUG   ' | tail -40
        fi
    } 2>&1 | tee "$out/app_start$run.txt"
done
exit 0
