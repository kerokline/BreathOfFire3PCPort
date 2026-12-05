#!/usr/bin/env bash
# A record of the narrow 64-bit design: it traced the narrow ELF (WC0-p, stage C),
# which stage D retired (docs/wide-image-stage-d.md, WD1-l and WD2-t). Kept as it ran
# (the owner has not said remove); its "below 4 GB" reading is the narrow design's
# question.
#
# Stage C, WC0-p, R1 (docs/wide-image-stage-c.md section 4): every mmap, mremap and brk of
# the narrow ELF's self-test and of one route, and every mapping below 4 GB that is not the
# image's - by tools/platform_probe/mmap_trace.c (ptrace with a seccomp filter: no strace,
# no root), with /proc/PID/maps sampled beside it as the cross-check. Linux x86-64. A game
# run: it needs an installed home and game data, and takes $LOCK (a directory) if set.
#
#   bash tools/platform_probe/mmap_trace_run.sh SRC_HOME OUT [ROUTE]
#
# SRC_HOME: a narrow ELF's home (bof3x, bof3x-launcher, libSDL3.so.0, DXVK's two libraries,
# the two .tsv files, setup.log, sources.toml, game/, cache/), as the launcher's setup makes
# it. OUT: a new directory; the home is copied to OUT/home, where bof3x becomes a wrapper
# that runs the ELF (OUT/home/real/bof3x) under the tracer. ROUTE: a recipe of tools/recipes
# (default field_menu, 1,454 recipe frames: inside 2,000 ticks), run by tools/input_run.py
# as D:\bof3x-runs\sb2\routes-scratch\route.sh runs it (orig6's settings, headless, the
# recipe save in slot 0; BOF3X_RECIPE_SAVES must name the recipe saves' folder). The Vulkan
# driver is whatever the loader picks: llvmpipe in the WSL, radv on a Radeon.
#
# The answers: OUT/mm_selftest.txt, OUT/mm_ROUTE.txt (a line a call; LOW lines are those
# asking for MAP_32BIT, or a hint or fixed address below 4 GB, or a result below 4 GB),
# OUT/maps_*.txt, the game's logs, and a summary on stdout.
set -u
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
src="${1:?SRC_HOME}"
out="${2:?OUT}"
route="${3:-field_menu}"
lock="${LOCK:-}"
mkdir -p "$out"
out="$(cd "$out" && pwd)"
H="$out/home"

cc -O2 -Wall -o "$out/mmap_trace" "$here/mmap_trace.c" || exit 1
rm -rf "$H"
mkdir -p "$H/real"
for f in bof3x-launcher libSDL3.so.0 libdxvk_d3d11.so.0 libdxvk_dxgi.so.0 music-names.tsv save-names.tsv setup.log \
         sources.toml game cache; do
    cp -a "$src/$f" "$H/" || exit 1
done
cp -a "$src/bof3x" "$H/real/bof3x"
for f in libSDL3.so.0 libdxvk_d3d11.so.0 libdxvk_dxgi.so.0 music-names.tsv save-names.tsv setup.log sources.toml game cache; do
    ln -s "../$f" "$H/real/$f"
done
# The launcher starts bof3x beside it: this wrapper. The ELF writes its log beside itself
# (real/bof3x.log); the harness reads bof3x.log here.
cat > "$H/bof3x" <<EOF
#!/bin/sh
ln -sfn real/bof3x.log "$H/bof3x.log"
exec "$out/mmap_trace" -o "\$(cat "$H/trace.out")" -- "$H/real/bof3x" "\$@"
EOF
chmod +x "$H/bof3x"

if [ -n "$lock" ]; then
    until mkdir "$lock" 2>/dev/null; do echo "$(date +%T) $lock held, waiting"; sleep 20; done
    trap 'rmdir "$lock"' EXIT
fi

# sample TAG: every 0.1 s, the game processes' /proc/PID/maps lines that start below 4 GB.
sample() {
    while sleep 0.1; do
        for p in $(pgrep -f "$H/real/bof3x"); do
            awk -v p="$p" '{ split($1, r, "-"); if (length(r[1]) <= 8) print p, $0 }' "/proc/$p/maps" 2>/dev/null
        done
    done >> "$out/maps_$1.txt"
}

summary() {
    local tag="$1" mm="$out/mm_$1.txt"
    echo "== $tag: $(grep -c '^ ' "$mm") calls: mmap $(grep -c ' mmap(' "$mm"), mremap $(grep -c ' mremap(' "$mm"), brk $(grep -c ' brk(' "$mm"); MAP_32BIT $(grep -c MAP_32BIT "$mm"); LOW $(grep -c ' LOW ' "$mm"); threads $(awk 'NR > 1 && $2 ~ /^[0-9]+$/ {print $2}' "$mm" | sort -u | wc -l)"
    echo "-- LOW mmap and mremap lines (the ELF's own included; its caller is real/bof3x):"
    grep ' LOW ' "$mm" | grep -v ' brk('
    echo "-- LOW brk lines by caller module:"
    grep ' LOW brk(' "$mm" | sed 's/.*caller //; s/+0x.*//' | sort | uniq -c
    echo "-- below 4 GB in /proc/PID/maps, each range once ($(wc -l < "$out/maps_$tag.txt") lines sampled):"
    cut -d' ' -f2- "$out/maps_$tag.txt" | sort -u
}

# The self-test, through the launcher (which waits for it with BOF3X_SELFTEST_ONLY).
echo "$out/mm_selftest.txt" > "$H/trace.out"
rm -f "$out/maps_selftest.txt"
sample selftest & S=$!
(cd "$H" && env -u DISPLAY -u WAYLAND_DISPLAY -u BOF3X_LANG SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy \
    BOF3X_SELFTEST_ONLY=1 ./bof3x-launcher --game "$H/game" --no-config > "$out/launcher_selftest.txt" 2>&1)
echo "self-test: launcher exit $?"
kill $S 2>/dev/null
cp "$H/real/bof3x.log" "$out/log_selftest.txt"
grep -m1 'self-test only' "$out/log_selftest.txt"
echo "FATAL $(grep -c FATAL "$out/log_selftest.txt"), CRASH $(grep -c '^CRASH' "$out/log_selftest.txt")"

# The route.
echo "$out/mm_$route.txt" > "$H/trace.out"
rm -rf "$out/maps_$route.txt" "$out/$route.dir" "$out/game_$route" "$H/real/bof3x.log"
sample "$route" & S=$!
(cd "$root" && env -u BOF3X_LANG BOF3X_OPT=none BOF3X_LAYERING=0 BOF3X_SCALE=2 \
    BOF3X_STATEHASH_SKIP="$root/tools/statehash_skip.txt" \
    python3 -u tools/input_run.py "tools/recipes/$route.txt" --host linux --elf "$H/bof3x" --only-slot0 \
    --out "$out/$route.dir" --run-game "$out/game_$route" --game "$H/game" --minutes 40 \
    --env BOF3X_STATEHASH="$out/$route.sh" > "$out/$route.runlog" 2>&1)
echo "$route: input_run exit $?"
kill $S 2>/dev/null
cp "$H/real/bof3x.log" "$out/log_$route.txt"
grep -E '^end:|recipe done' "$out/$route.runlog" | tail -2
grep -o 'randlog     frame [0-9]*' "$out/log_$route.txt" | tail -1
echo "FATAL $(grep -c FATAL "$out/log_$route.txt"), CRASH $(grep -c '^CRASH' "$out/log_$route.txt")"
grep -m3 -E 'Driver  |info:  [A-Za-z].*\(.*bits\)' "$H/real/bof3x_d3d11.log" 2>/dev/null

summary selftest
summary "$route"
exit 0
