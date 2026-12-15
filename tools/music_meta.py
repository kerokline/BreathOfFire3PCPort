#!/usr/bin/env python3
"""The music's starts and stops of a run, as numbers, and two runs compared.

A run with BOF3X_MUSIC_META=1 logs `music_meta` lines (src/audio/sound_sdl.cpp
MusicMeta, src/game/platform/music.cpp Music_Start):

  start  Frame_Counter, the track, the stream sample the ring begins with
         (0: from the top; else the resume's point)
  play   the buffer's level at its Play, in hundredths of a decibel
  head   the peak and RMS of what it gave the mix in its first 50 ms
  stop   the frames it played, its level then, the peak of its last 10 ms and
         the largest gain step in one output frame

They are numbers of the sound and hold none of it, so a table of them can be
kept and compared between builds and releases, where a capture of the mix
(BOF3X_MIX_PCM) is the game's sound and two runs' captures are never the same
samples.

  python tools/music_meta.py LOG            the table
  python tools/music_meta.py LOG --tsv      the same, tab-separated
  python tools/music_meta.py A.log B.log    B against A, row by row

In a comparison the track and the levels are the game's logic and
must be equal; the decibel readings depend on where the device's thread stood
and are equal within --tolerance (6 dB), a reading under -50 dB taken as -50
(two kinds of near silence are not a difference). Exit 1 when a row differs.
"""
import argparse
import re
import sys

START = re.compile(r'^music_meta  start: Frame_Counter (\d+), track (-?\d+), from sample (\d+)')
PLAY = re.compile(r'^music_meta  play: level (-?\d+)')
HEAD = re.compile(r'^music_meta  head: (\d+) frames, peak (-?[\d.]+) dB, rms (-?[\d.]+) dB')
STOP = re.compile(r'^music_meta  stop: after (\d+) frames, level (-?\d+) hundredths of a dB, '
                  r'last 10 ms peak (-?[\d.]+) dB, largest gain step (-?[\d.]+) dB')

COLUMNS = ('fc', 'track', 'sample', 'level', 'head_peak', 'head_rms', 'frames', 'stop_level', 'tail_peak', 'step')
EXACT = ('track', 'level', 'stop_level')
NEAR = ('head_peak', 'head_rms', 'tail_peak', 'step')
FLOOR = -50.0


def read(path):
    rows = []
    row = None

    def new():
        rows.append(dict.fromkeys(COLUMNS))
        return rows[-1]

    with open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            if not line.startswith('music_meta'):
                continue
            m = START.match(line)
            if m:
                row = new()
                row['fc'], row['track'], row['sample'] = int(m[1]), int(m[2]), int(m[3])
                continue
            m = PLAY.match(line)
            if m:
                if row is None or row['level'] is not None:  # a Play with no Music_Start: Music_Resume's
                    row = new()
                row['level'] = int(m[1])
                continue
            if row is None:
                continue
            m = HEAD.match(line)
            if m:
                row['head_peak'], row['head_rms'] = float(m[2]), float(m[3])
                continue
            m = STOP.match(line)
            if m:
                row['frames'], row['stop_level'] = int(m[1]), int(m[2])
                row['tail_peak'], row['step'] = float(m[3]), float(m[4])
    return rows


def cell(v):
    return '-' if v is None else ('%.1f' % v if isinstance(v, float) else str(v))


def table(rows, tsv):
    if tsv:
        print('\t'.join(COLUMNS))
        for r in rows:
            print('\t'.join(cell(r[c]) for c in COLUMNS))
        return
    widths = [max(len(c), *(len(cell(r[c])) for r in rows)) if rows else len(c) for c in COLUMNS]
    print('  '.join(c.rjust(w) for c, w in zip(COLUMNS, widths)))
    for r in rows:
        print('  '.join(cell(r[c]).rjust(w) for c, w in zip(COLUMNS, widths)))
    print('%d music plays. level and stop_level: hundredths of a dB; head (first 50 ms), tail (last 10 ms) and step '
          '(largest gain change in one output frame, of full scale): dB.' % len(rows))


def compare(a, b, tolerance, samples):
    bad = 0
    if len(a) != len(b):
        print('%d plays against %d' % (len(a), len(b)))
        bad += 1
    for i, (x, y) in enumerate(zip(a, b)):
        diffs = []
        for c in EXACT:
            if x[c] != y[c]:
                diffs.append('%s %s -> %s' % (c, cell(x[c]), cell(y[c])))
        # A resume's sample is the device's heard position at the halt: it moves by a device period between runs.
        if (x['sample'] == 0) != (y['sample'] == 0) or abs(x['sample'] - y['sample']) > samples:
            diffs.append('sample %s -> %s' % (cell(x['sample']), cell(y['sample'])))
        for c in NEAR:
            if (x[c] is None) != (y[c] is None) or (x[c] is not None and abs(max(x[c], FLOOR) - max(y[c], FLOOR)) > tolerance):
                diffs.append('%s %s -> %s' % (c, cell(x[c]), cell(y[c])))
        if diffs:
            bad += 1
            print('play %d (Frame_Counter %s, track %s): %s' % (i, cell(x['fc']), cell(x['track']), '; '.join(diffs)))
    print('%d of %d plays differ' % (bad, max(len(a), len(b))) if bad else 'the %d plays agree' % len(a))
    return 1 if bad else 0


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('log')
    p.add_argument('other', nargs='?', help='a second log: compared against the first')
    p.add_argument('--tsv', action='store_true')
    p.add_argument('--tolerance', type=float, default=6.0, help='decibels two readings may differ by (default 6)')
    p.add_argument('--samples', type=int, default=4096, help='samples two resume points may differ by (default 4096)')
    a = p.parse_args()
    rows = read(a.log)
    if a.other is None:
        table(rows, a.tsv)
        return 0
    return compare(rows, read(a.other), a.tolerance, a.samples)


if __name__ == '__main__':
    sys.exit(main())
