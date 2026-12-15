#!/usr/bin/env python
"""Frame times from a BOF3X_FPS_LOG=2 log: engine passes and presented frames.

The game writes one "frame" line for every pass of WinMain's loop
(src/game/platform/magic_080.cpp):

    frame       fc N t T pass P draw D logic L shown S mid M wait W tick K midms X

t is the pass's start in ms from the first pass; pass, draw and logic are
times in ms; shown and mid are when the pass presented its frame and its
in-between (smooth motion), ms into the pass, -1 for none. wait is the whole
wait for the deadline, tick the longest Sound_Tick inside it, midms the
in-between's build and present. A pass is draw, then wait, then logic; what
is left ("other" below) is the message step, the function keys and the
calls after the logic.

Two series come from that:

  engine     one interval per pass: the time from one logic frame to the next
  presented  the time between one picture reaching the screen and the next,
             in-betweens included

For each: the mean, the 1% low and the 0.1% low (the mean of the slowest 1%
and 0.1% of intervals, as a rate), the longest interval, and the worst
spikes with their Frame_Counter. With BOF3X_DATLOG=1 in the same run, each
spike also names the files LoadDatFile walked within two frames of it.

    python tools/frame_times.py <bof3x.log> [--top 15] [--fc 1200-4800]
"""

import argparse
import re
import sys

FRAME = re.compile(
    r"frame\s+fc (\d+) t (-?[\d.]+) pass (-?[\d.]+) draw (-?[\d.]+) logic (-?[\d.]+) shown (-?[\d.]+) mid (-?[\d.]+)"
    r" wait (-?[\d.]+) tick (-?[\d.]+) midms (-?[\d.]+)")
DATLOG = re.compile(r"datlog\s+f(\d+) area (\d+) mode (\d+) file (0x[0-9A-Fa-f]+) (.*?) caller ")

# A gap this long between two passes is time away from the game (the window
# not active, a debugger), not a frame: the series is cut there. A pass whose
# own draw and logic took half of it is a frame however long (the Pi's 3.7 s
# resume, 2026-12-15, was cut by the length alone and left out of its table).
BREAK_MS = 2000.0


def is_break(fr):
    return fr[2] >= BREAK_MS and fr[3] + fr[4] < fr[2] / 2


def low(intervals, fraction):
    """The mean of the slowest `fraction` of the intervals, as frames a second."""
    worst = sorted(intervals, reverse=True)
    n = max(1, int(len(worst) * fraction))
    return 1000.0 / (sum(worst[:n]) / n)


def summary(name, intervals):
    if not intervals:
        print(f"{name}: no intervals")
        return
    mean = sum(intervals) / len(intervals)
    print(f"{name}: {len(intervals)} intervals, mean {mean:.2f} ms ({1000.0 / mean:.2f} a second)")
    print(f"  1% low   {low(intervals, 0.01):6.2f} a second")
    print(f"  0.1% low {low(intervals, 0.001):6.2f} a second")
    print(f"  longest  {max(intervals):.1f} ms")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("log")
    ap.add_argument("--top", type=int, default=15, help="how many spikes to list for each series (default 15)")
    ap.add_argument("--fc", help="only passes with Frame_Counter in FIRST-LAST")
    args = ap.parse_args()
    first, last = 0, 1 << 62
    if args.fc:
        a, _, b = args.fc.partition("-")
        first, last = int(a), int(b or a)

    frames = []   # (fc, t, pass, draw, logic, shown, mid, wait, tick, midms)
    loads = {}    # fc -> ["area A mode M file", ...]
    with open(args.log, encoding="utf-8", errors="replace") as f:
        for line in f:
            m = FRAME.search(line)
            if m:
                fc = int(m.group(1))
                if first <= fc <= last:
                    frames.append((fc,) + tuple(float(m.group(i)) for i in range(2, 11)))
                continue
            m = DATLOG.search(line)
            if m:
                loads.setdefault(int(m.group(1)), []).append(
                    f"area {m.group(2)} mode {m.group(3)} {m.group(4)} {m.group(5)}")
    if not frames:
        sys.exit("no frame lines: run the game with BOF3X_FPS_LOG=2")

    def near(fc):
        out = []
        for k in range(fc - 2, fc + 3):
            out += loads.get(k, [])
        return out

    # Engine: each pass is one interval, unless it is a break.
    engine = [(fr[2], fr) for fr in frames if not is_break(fr)]
    breaks = [fr for fr in frames if is_break(fr)]
    # Presented: every present's time, in order; an interval belongs to the
    # pass whose present ends it.
    presents = []   # (time, fc, kind)
    for fc, t, _pass, _draw, _logic, shown, mid, _wait, _tick, _midms in frames:
        if shown >= 0:
            presents.append((t + shown, fc, "frame"))
        if mid >= 0:
            presents.append((t + mid, fc, "in-between"))
    presents.sort()
    shown_gaps = [(b[0] - a[0], b) for a, b in zip(presents, presents[1:]) if b[0] - a[0] < BREAK_MS]

    span = frames[-1][1] + frames[-1][2] - frames[0][1]
    undrawn = sum(1 for fr in frames if fr[5] < 0)
    mids = sum(1 for fr in frames if fr[6] >= 0)
    print(f"{len(frames)} passes, Frame_Counter {frames[0][0]}..{frames[-1][0]}, {span / 1000.0:.1f} s")
    print(f"{undrawn} passes showed no frame; {mids} showed an in-between")
    for fr in breaks:
        print(f"left out as time away from the game: Frame_Counter {fr[0]}, {fr[2]:.1f} ms "
              f"(draw {fr[3]:.1f}, logic {fr[4]:.1f})")
    print()
    summary("engine", [g for g, _ in engine])
    print()
    summary("presented", [g for g, _ in shown_gaps])

    print()
    print(f"engine: the {args.top} longest passes")
    for gap, fr in sorted(engine, key=lambda e: -e[0])[:args.top]:
        fc, _t, _pass, draw, logic, _shown, _mid, wait, tick, midms = fr
        # The wait is to the deadline: its ordinary length is not a cost. What a
        # pass spent is its draw, its logic, the wait's two pieces and the rest.
        other = gap - draw - logic - wait
        print(f"  fc {fc:7d}  {gap:7.1f} ms  (draw {draw:.1f}, logic {logic:.1f}, wait {wait:.1f} with sound tick "
              f"{tick:.1f} and in-between {midms:.1f}, other {other:.1f})")
        for text in near(fc):
            print(f"              loaded: {text}")
    print()
    print(f"presented: the {args.top} longest waits for a picture")
    for gap, (_time, fc, kind) in sorted(shown_gaps, key=lambda e: -e[0])[:args.top]:
        print(f"  fc {fc:7d}  {gap:7.1f} ms  (ended by the pass's {kind})")
        for text in near(fc):
            print(f"              loaded: {text}")


if __name__ == "__main__":
    main()
