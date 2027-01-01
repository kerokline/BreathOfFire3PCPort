#!/usr/bin/env python
"""Replay a fight from the corridor behind Angel Tower's ledge (area 83, rows 48-49) with another
area's battle placement map left in memory (docs/angel-tower-ledge.md 10).

    python tools/ledge_stale_map.py --exe <BOF3.exe> --area AREA083.EMI AREA082.EMI [AREA084.EMI ...]

The files are PlayStation .EMIs of any region, taken with tools/psx_disc.py get. The first run uses
the area's own map, for comparison. The wide member is first in the battle order (Garr first). A
setup is one start half cell, facing and Rand bit. Enemies, objects and the on-screen test are not
modelled. Prints counts and cells, never section bytes (CLAUDE.md rule 1).
"""
import argparse, collections, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ledge_replay as L
from region_twin_map import emi_sections

FORMATIONS = ['Normal', 'Attack', 'Defense', 'Chain', 'Magic', 'Refuge']
RING = 39       # the walkway is at 40, the corridor at 24 (mean corner height)

def sections(path): return {dest: data for i, dest, data in emi_sections(path)}

def placement_map(secs): return secs[0x8002A000] if 0x8002A000 in secs else secs[0x80032000]   # JP, Western

def load(area_path, map_path):
    secs = sections(area_path)
    A = L.Area.__new__(L.Area)
    A.m = secs[0x80104000]
    A.w, A.d = A.m[0], A.m[1]
    A.plane = struct.unpack_from('<I', A.m, 0x14)[0] * 4
    A.n = A.w * A.d
    A.nib = placement_map(sections(map_path))
    A._pc = {}
    return A

def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--exe', required=True)
    ap.add_argument('--area', required=True, help='AREA083.EMI')
    ap.add_argument('maps', nargs='+', help='the areas whose placement map is tried')
    a = ap.parse_args()
    L.OFFS, L.RECENTRE = L.exe_tables(a.exe)
    for path in [a.area] + a.maps:
        A = load(a.area, path)
        print('placement map of', os.path.basename(path))
        for f, name in enumerate(FORMATIONS):
            flat, some, whole, starts = 0, 0, 0, collections.Counter()
            for z in (48, 49):
                for x in range(48, 67):
                    if A.blocked(x, z): continue
                    for hx in (0, .5):
                        for hz in (0, .5):
                            for facing in range(4):
                                for r in (0, 1):
                                    p = L.place_party(A, int((x + hx) * 65536), int((z + hz) * 65536), 3, f, facing, [1, 0, 0], r)
                                    if not p: continue
                                    up = sum(A.mean(L.cell(q[0]), L.cell(q[1])) >= RING for q in p)
                                    if not up: flat += 1; continue
                                    some += 1; whole += up == 3; starts[(x + hx, z + hz)] += 1
            print('  %-8s on the ledge %3d (whole party %3d), all on the floor %3d  %s' % (name, some, whole, flat, dict(starts) if some <= 20 else ''))

if __name__ == '__main__':
    main()
