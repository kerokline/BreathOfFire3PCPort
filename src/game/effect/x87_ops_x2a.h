// Unit X2-a's additions to x87_ops.h (the x87 round, wave X2;
// docs/x87-yield-round.md 8.7): the instructions its effect files need that the
// header lacks. Three units share x87_ops.h and none edits it, so these wait
// here, used by X2-a's files alone, for the coordinator to move into the
// header at the merge. Each is a composition of the header's own Apply and its
// NaN rules, or a compare's flags; each was run against the real x87 under
// 0x027F by X2-a's scratch probe (x2a-scratch/ops_probe_x2a.cpp: every NaN
// class, infinities, zeros, denormals and random bits, i686 and x86-64 builds).
#pragma once

#include <cstdint>

#include "game/platform/x87_ops.h"

namespace bof3::x87::x2a {

// fiadd dword m: the integer exact, never a NaN
inline St Fiadd(St a, std::int32_t m) { return Apply(a, static_cast<double>(m), false, Op::kAdd); }

// fadd st(0), st(i) / fsub st(0), st(i): two registers, both quiet if NaNs.
// fsubp st(1), st(0) is Fsub(st(1), st(0)).
inline St Fadd(St a, St b) { return Apply(a, b.v, false, Op::kAdd); }
inline St Fsub(St a, St b) { return Apply(a, b.v, false, Op::kSub); }

// The condition bits a compare of st(0) with `b` sets (fcom / fcomp dword m,
// fcompp against st(1)): C0 when st(0) < b, C3 when equal, all three (C0, C2,
// C3) when unordered (a NaN either side). The NaN's payload and sign never
// matter: only whether one is there. `b` as a register holds it (a float
// widened exactly, an integer exact).
// `test ah, 1` (C0): below or unordered.
inline bool FcomC0(St a, double b) { return !(a.v >= b); }
// `test ah, 0x41` (C0 | C3): below, equal or unordered.
inline bool FcomC0C3(St a, double b) { return !(a.v > b); }

}  // namespace bof3::x87::x2a
