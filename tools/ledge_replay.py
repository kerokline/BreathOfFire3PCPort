#!/usr/bin/env python
"""Replay the random battle's party placement from every floor position of an area and flag
the positions from which a member lands on markedly higher ground, or past a wall or gap the walk cannot cross (docs/angel-tower-ledge.md 4).

    python tools/ledge_replay.py --exe <BOF3.exe> [--lift 4] [--quiet] AREA084.EMI [AREA083.EMI ...]

The area files are PlayStation .EMIs taken from a disc with tools/psx_disc.py get (the map at
load address 0x80104000 and the placement map at 0x8002A000 are read; they are identical on
every held disc for the areas measured so far). The placement rules are inventory_ops.cpp's
(Encounter_PlaceParty, _PlaceMember, _MemberClear, _MemberStands, _CellFits, _StepOpen,
_PathClear, AreaMap_CellNibble) and AreaMap_Elevation with MapView_HeightScale 0; the
formation offsets (0x6698B0) and the six recentres (0x669C80) are read from the player's
BOF3.exe. Objects are not modelled. Prints counts, cells and lifts, never section bytes
(CLAUDE.md rule 1); keep its output out of the tree.
"""
import argparse, struct, sys, os, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from region_twin_map import emi_sections

def exe_tables(path):
    d = open(path, 'rb').read()
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    nsec = struct.unpack_from('<H', d, pe + 6)[0]
    opt = struct.unpack_from('<H', d, pe + 20)[0]
    base = struct.unpack_from('<I', d, pe + 24 + 28)[0]
    secs = [struct.unpack_from('<4I', d, pe + 24 + opt + 40 * i + 8) for i in range(nsec)]
    def rd(va, n):
        for vs, sva, rs, ro in secs:
            if sva <= va - base < sva + rs:
                return d[ro + (va - base - sva):ro + (va - base - sva) + n]
        raise SystemExit('address 0x%X not in the exe' % va)
    offs = [struct.unpack_from('<ii', rd(0x6698B0, 240), 8 * i) for i in range(30)]
    rec = [struct.unpack_from('<ii', rd(0x669C80, 48), 8 * k) for k in range(6)]
    return offs, rec

OFFS, RECENTRE = None, None
FIXED_RECENTRE = False   # --fixed-recentre: the recentre's path test from (x, z) instead of Capcom's (z, z)

def s8(b): return b - 256 if b > 127 else b
def u16(v): return v & 0xFFFF
def s16(v):
    v &= 0xFFFF
    return v - 0x10000 if v & 0x8000 else v
def cell(v): return (((v + 0x80000000) & 0xFFFFFFFF) - 0x80000000) >> 16

class Area:
    def __init__(self, path):
        secs = {dest: data for i, dest, data in emi_sections(path)}
        m = secs[0x80104000]
        self.m = m
        self.w, self.d = m[0], m[1]
        self.plane = struct.unpack_from('<I', m, 0x14)[0] * 4
        self.nib = secs[0x8002A000]
        self.n = self.w * self.d

    def corner(self, k):  # byte k of the corner block
        return s8(self.m[0x30 + k])

    def cellbyte(self, x, z): return self.m[self.plane + z * self.w + x]

    def blocked(self, x, z):
        hi = self.cellbyte(x, z) >> 4
        return hi in (1, 2, 3, 4, 5, 0xA, 0xB, 0xF)

    def nibble(self, x, z):
        if u16(x) >= self.w or u16(z) >= self.d: return 0
        i = u16(self.w * u16(z) + u16(x))
        b = self.nib[i >> 1]
        return (b & 15) if i & 1 else (b >> 4)

    def elevation(self, x, z):  # AreaMap_Elevation with MapView_HeightScale 0
        cx, cz = s16(x >> 16), s16(z >> 16)
        if cz >= self.d or cx >= self.w or cz < 0 or cx < 0: return None
        base = (cx + cz * self.w) * 4
        c = lambda k: self.corner(base + k) if 0 <= base + k < self.n * 4 else 0
        hx, hz = (x & 0x8000) != 0, (z & 0x8000) != 0
        w = self.w
        if not hx and not hz: return (c(2) + c(1)) * 16
        if hx != hz:
            if hx: a, b, dd, e = c(1), c(3), c(4), c(6)
            else: a, b, dd, e = c(2), c(3), c(4 * w), c(4 * w + 1)
            return max(a + b, dd + e) * 16
        return max(c(3), c(6), c(4 * w + 4), c(4 * w + 1)) * 32

    def mean(self, x, z):
        base = (x + z * self.w) * 4
        return sum(self.corner(base + k) for k in range(4)) / 4

    # --- the placement's geometry (inventory_ops.cpp) ---
    def step_open(self, x0, z0, x1, z1):
        a, c, b, d = x0, z0, x1, z1
        if s16(a) == s16(b) and s16(c) == s16(d): return True
        if s16(a) > s16(b) or (s16(a) == s16(b) and s16(c) > s16(d)):
            a, b = b, a; c, d = d, c
        if s16(a) != s16(b):
            if s16(c) == s16(d):
                v = self.nibble(a, c)
                return v >= 2 and v != 3
        elif s16(c) != s16(d):
            return self.nibble(a, c) >= 3
        product = s16(b - a) * s16(d - c)
        if product > 0: return self.nibble(a, c) >= 5
        near = self.nibble(a, c)
        if self.nibble(a, d) >= 4: return True
        if near < 2 or near == 3: return False
        return self.nibble(a, d) >= 3

    def path_clear(self, x0, z0, x1, z1):
        key = (u16(x0), u16(z0), u16(x1), u16(z1))
        if key in self._pc: return self._pc[key]
        r = self._path_clear(x0, z0, x1, z1)
        self._pc[key] = r
        return r

    def _path_clear(self, x0, z0, x1, z1):
        a0, a1, a2, a3 = x0, z0, x1, z1
        sign = lambda v: 1 if s16(v) > 0 else -1 if s16(v) < 0 else 0
        for _ in range(2):
            dx, dz = a2 - a0, a3 - a1
            sx, sz = sign(dx), sign(dz)
            budget = (abs(s16(dz)) + abs(s16(dx))) & 0xFF
            if not budget & 0x80:
                x, z = a0, a1
                while True:
                    moved = False; z_step = True
                    if u16(x) != u16(a2):
                        nx = x + sx
                        if self.step_open(x, z, nx, z): x = nx; budget = (budget - 1) & 0xFF; moved = True
                    if u16(x) == u16(a2):
                        if u16(z) == u16(a3): return True
                    elif u16(z) == u16(a3):
                        z_step = False
                    if z_step:
                        nz = z + sz
                        if self.step_open(x, z, x, nz): z = nz; budget = (budget - 1) & 0xFF; moved = True
                    if u16(x) == u16(a2) and u16(z) == u16(a3): return True
                    if not moved: break
                    if budget & 0x80: break
            a0, a2 = a2, a0; a1, a3 = a3, a1
        return False

    def cell_fits(self, x, z, size):
        s = size << 15
        xs, zs = x - s, z - s
        v = self.nibble(cell(xs), cell(zs))
        b = (size * 4 + 1) & 0xFF
        if v < b: return False
        if v >= b + 4: return True
        xf, zf = u16(xs), u16(zs)
        if xf == 0:
            if zf == 0: return v == b
            return v in (b + 2, b + 3)
        if zf != 0: return False
        return v in (b + 1, b + 3)

def apart(x0, z0, x1, z1, s0, s1):
    sm = ((s1 + 1) << 15) + ((s0 + 1) << 15)
    return abs(x0 - x1) >= sm or abs(z0 - z1) >= sm

def place_party(A, cx0, cz0, n, formation, facing, wide, r):
    """-> list of (x, z) per member index, or None when the placement fails."""
    order = list(range(3))
    placed = [False] * 3
    pos = [None] * 3
    swapped = False
    limit = n - 1
    for _ in range(n):
        for j in range(max(limit, 0)):
            a, b = order[j], order[j + 1]
            if wide[a] < wide[b]:
                order[j], order[j + 1] = b, a; swapped = True
        limit -= 1
    cx, cz = cx0, cz0
    if n and swapped:
        x = z = 0
        for k in range(6):
            x, z = RECENTRE[k][0] + cx, RECENTRE[k][1] + cz
            start_x = cell(cx) if FIXED_RECENTRE else cell(cz)
            if A.cell_fits(x, z, 1) and A.path_clear(start_x, cell(cz), cell(x), cell(z)): break
        cx, cz = x, z
    for m in order[:n]:
        last = n - 1
        dx, dz = OFFS[(last * last + formation) * 3 + m]
        sign = lambda v: 1 if v > 0 else -1 if v < 0 else 0
        sx, sz = sign(-dx) << 15, sign(-dz) << 15
        c = facing
        while c != 2:
            dx, dz = dz, -dx; sx, sz = sz, -sx; c = (c + 1) & 3
        ok = False
        for p in range(2):
            x, z = cx + dx, cz + dz
            for t in range(8):
                clear = all(apart(x, z, pos[k][0], pos[k][1], wide[m], wide[k]) for k in range(3) if k != m and placed[k])
                if clear and A.path_clear(cell(cx), cell(cz), cell(x), cell(z)) and A.cell_fits(x, z, wide[m]):
                    placed[m] = True; pos[m] = (x, z); ok = True; break
                if (r ^ p) != 0: x += sx
                else: z += sz
            if ok: break
        if not ok: return None
    return pos

def step_ok(A, x, z, nx, nz, step):
    """A walking step between two adjacent cells: both unblocked, and the shared edge's corner sums
    within `step` x 2 of each other (AreaMap_TooSteep: |(a + b) - (d + e)| << 4 above 0x40 refuses,
    so two flat cells may differ by at most 2 corner units)."""
    if not (0 <= nx < A.w and 0 <= nz < A.d) or A.blocked(nx, nz): return False
    b1, b2 = (x + z * A.w) * 4, (nx + nz * A.w) * 4
    c = A.corner
    if nz == z:   # along x
        if nx > x: s1, s2 = c(b1 + 1) + c(b1 + 3), c(b2 + 0) + c(b2 + 2)
        else:      s1, s2 = c(b1 + 0) + c(b1 + 2), c(b2 + 1) + c(b2 + 3)
    else:         # along z
        if nz > z: s1, s2 = c(b1 + 2) + c(b1 + 3), c(b2 + 0) + c(b2 + 1)
        else:      s1, s2 = c(b1 + 0) + c(b1 + 1), c(b2 + 2) + c(b2 + 3)
    return abs(s1 - s2) <= 2 * step

def walk_dist(A, sx, sz, limit, step):
    """Walking distance in cells over the collision bytes and the slope rule, None past `limit`."""
    dist = {(sx, sz): 0}
    frontier = [(sx, sz)]
    for d in range(limit):
        nxt = []
        for x, z in frontier:
            for nx, nz in ((x + 1, z), (x - 1, z), (x, z + 1), (x, z - 1)):
                if (nx, nz) not in dist and step_ok(A, x, z, nx, nz, step):
                    dist[(nx, nz)] = d + 1
                    nxt.append((nx, nz))
        frontier = nxt
    return dist

def run(path, delta=4.0, far=8, step=2, show=True):
    """Flags a start when a member lands (a) on ground `delta`+ corner units higher, or (b) on a
    cell whose walking distance from the start is `far`+ cells or unreachable - a wall or gap the
    placement path crosses that the walk cannot."""
    global OFFS, RECENTRE, FIXED_RECENTRE
    A = Area(path); A._pc = {}
    w, d = A.w, A.d
    means = [[A.mean(x, z) for x in range(w)] for z in range(d)]
    out = collections.defaultdict(list)   # start cell -> list of scenarios
    for z in range(d):
        for x in range(w):
            if A.blocked(x, z): continue
            dist = walk_dist(A, x, z, far, step)
            m0 = means[z][x]
            found = {}
            for hx in (0, 0x8000):
                for hz in (0, 0x8000):
                    cx, cz = (x << 16) + hx, (z << 16) + hz
                    for n in (3, 2):
                        for widec in ([0, 0, 0], [1, 0, 0], [0, 1, 0], [0, 0, 1]):
                            if n == 2 and widec[2]: continue
                            for f in range(6):
                                for facing in range(4):
                                    for r in (0, 1):
                                        pos = place_party(A, cx, cz, n, f, facing, widec, r)
                                        if pos is None: continue
                                        for m in range(n):
                                            lx, lz = cell(pos[m][0]), cell(pos[m][1])
                                            lift = means[lz][lx] - m0 if 0 <= lx < w and 0 <= lz < d else 0.0
                                            wd = dist.get((lx, lz))
                                            if lift >= delta or wd is None:
                                                out[(x, z)].append((m, lift, (lx, lz), n, tuple(widec), f, facing, r, hx, hz, wd))
    print(f"== {os.path.basename(path)}: {w} x {d} cells; starts flagged (lift {delta}+ or walk {far}+ away): {len(out)}")
    if show:
        rows = []
        for z in range(d):
            line = ''
            for x in range(w):
                m = means[z][x]
                ch = '#' if A.blocked(x, z) else ('.' if A.nibble(x, z) == 0 else (chr(ord('a') + int(max(0, min(25, (m + 100) // 8))))))
                if (x, z) in out:
                    kinds = {('W' if s[10] is None else 'L') for s in out[(x, z)]}
                    ch = 'W' if 'W' in kinds else 'L'
                line += ch
            rows.append(f"{z:3d} {line}")
        print(chr(10).join(rows))
        print("legend: # blocked cell byte; . no placement nibble; a..z mean corner height (8 units a letter, 'm' about 0); W a member lands where the walk does not reach; L a lift only")
    tot = collections.Counter()
    for k, v in out.items():
        for s in v: tot[(k, s[0])] += 1
    for (k, m), c in sorted(tot.items(), key=lambda kv: -kv[1])[:40]:
        v = [s for s in out[k] if s[0] == m]
        lands = collections.Counter(s[2] for s in v)
        lifts = sorted({round(s[1], 1) for s in v})
        forms = collections.Counter((s[3], s[5]) for s in v)
        facings = collections.Counter(s[6] for s in v)
        wides = collections.Counter(s[4] for s in v)
        walls = sum(1 for s in v if s[10] is None)
        print(f"  start {k} member {m}: {c} scenarios ({walls} past a wall), lands {dict(lands.most_common(3))}, lift {lifts[0]}..{lifts[-1]}, (party, formation) {dict(forms)}, facing {dict(facings)}, wide slot {dict(wides)}")
    return out

if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--exe', required=True, help="the player's BOF3.exe (the two tables are read from it)")
    ap.add_argument('--lift', type=float, default=4.0, help='the smallest lift reported, in corner units')
    ap.add_argument('--fixed-recentre', action='store_true', help="the recentre's path test from the centre's own cell (x, z), not Capcom's (z, z)")
    ap.add_argument('--step', type=int, default=2, help='the tallest step the walk model climbs, in corner units (AreaMap_TooSteep: 2)')
    ap.add_argument('--far', type=int, default=8, help='a landing this many cells of walking away (or unreachable) is flagged')
    ap.add_argument('--quiet', action='store_true', help='no map, the start list only')
    ap.add_argument('areas', nargs='+')
    a = ap.parse_args()
    OFFS, RECENTRE = exe_tables(a.exe)
    FIXED_RECENTRE = a.fixed_recentre
    for p in a.areas:
        run(p, delta=a.lift, far=a.far, step=a.step, show=not a.quiet)
