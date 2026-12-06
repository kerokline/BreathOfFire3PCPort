// x87_convert.h against the x87 itself (the x87 round, unit X0-c): the i686
// build's half of the self-test in x87_convert.cpp. Each reference below is
// the instruction, run under a stated control word and the caller's word put
// back; _ftol is its sequence as read from BOF3.exe (tools/pe_disasm.py
// 0x5B9550:15, 2026-12-05) and, in the hosted build, Capcom's own at
// 0x5B9550. The answers are compared, never stored.
#include <bit>
#include <cinttypes>
#include <cstdint>
#include <initializer_list>

#include "game/platform/x87_convert.h"
#include "hook/log.h"

namespace bof3::x87 {

namespace {

// The control word: every exception masked (0x3F, and bit 6 as the game's
// 0x027F has it), precision `pc` (0 = 24, 2 = 53, 3 = 64 bits), rounding `r`.
std::uint16_t Word(Round r, unsigned pc) {
    return static_cast<std::uint16_t>(0x007Fu | (pc << 8) | (static_cast<unsigned>(r) << 10));
}

std::int64_t X87Fistp16(const std::uint64_t& v, std::uint16_t cw) {
    std::int16_t out;
    std::uint16_t saved;
    __asm__ volatile("fnstcw %[saved]\n\tfldcw %[cw]\n\tfldl %[v]\n\tfistps %[out]\n\tfldcw %[saved]"
                     : [out] "=m"(out), [saved] "=m"(saved)
                     : [cw] "m"(cw), [v] "m"(v)
                     : "st");
    return out;
}

std::int64_t X87Fistp32(const std::uint64_t& v, std::uint16_t cw) {
    std::int32_t out;
    std::uint16_t saved;
    __asm__ volatile("fnstcw %[saved]\n\tfldcw %[cw]\n\tfldl %[v]\n\tfistpl %[out]\n\tfldcw %[saved]"
                     : [out] "=m"(out), [saved] "=m"(saved)
                     : [cw] "m"(cw), [v] "m"(v)
                     : "st");
    return out;
}

std::int64_t X87Fistp64(const std::uint64_t& v, std::uint16_t cw) {
    std::int64_t out;
    std::uint16_t saved;
    __asm__ volatile("fnstcw %[saved]\n\tfldcw %[cw]\n\tfldl %[v]\n\tfistpll %[out]\n\tfldcw %[saved]"
                     : [out] "=m"(out), [saved] "=m"(saved)
                     : [cw] "m"(cw), [v] "m"(v)
                     : "st");
    return out;
}

std::uint64_t X87Frndint(const std::uint64_t& v, std::uint16_t cw) {
    std::uint64_t out;
    std::uint16_t saved;
    __asm__ volatile("fnstcw %[saved]\n\tfldcw %[cw]\n\tfldl %[v]\n\tfrndint\n\tfstpl %[out]\n\tfldcw %[saved]"
                     : [out] "=m"(out), [saved] "=m"(saved)
                     : [cw] "m"(cw), [v] "m"(v)
                     : "st");
    return out;
}

// _ftol's sequence under the caller's word `cw`: fnstcw, or ah 0x0C into a
// copy, fldcw it, fistp qword, fldcw the saved word.
std::int64_t X87FtolSequence(const std::uint64_t& v, std::uint16_t cw) {
    std::int64_t out;
    std::uint16_t outer, saved, chop;
    __asm__ volatile(
        "fnstcw %[outer]\n\t"
        "fldcw %[cw]\n\t"
        "fldl %[v]\n\t"
        "fnstcw %[saved]\n\t"
        "movw %[saved], %%ax\n\t"
        "orb $0x0C, %%ah\n\t"
        "movw %%ax, %[chop]\n\t"
        "fldcw %[chop]\n\t"
        "fistpll %[out]\n\t"
        "fldcw %[saved]\n\t"
        "fldcw %[outer]"
        : [out] "=m"(out), [outer] "=m"(outer), [saved] "=m"(saved), [chop] "=m"(chop)
        : [cw] "m"(cw), [v] "m"(v)
        : "eax", "st", "cc");
    return out;
}

// Capcom's _ftol (hosted only: BOF3.exe's code is in the process). Register
// convention: st(0) popped, edx:eax the answer; ebx, esi, edi, ebp kept.
std::int64_t CapcomFtol(const std::uint64_t& v, std::uint16_t cw) {
    std::uint32_t lo, hi;
    std::uint16_t outer;
    const std::uint32_t entry = 0x5B9550;   // Crt_ftol (symbols.toml)
    __asm__ volatile(
        "fnstcw %[outer]\n\t"
        "fldcw %[cw]\n\t"
        "fldl %[v]\n\t"
        "call *%[entry]\n\t"
        "fldcw %[outer]"
        : "=a"(lo), "=d"(hi), [outer] "=m"(outer)
        : [cw] "m"(cw), [v] "m"(v), [entry] "c"(entry)
        : "st", "cc", "memory");
    return static_cast<std::int64_t>((static_cast<std::uint64_t>(hi) << 32) | lo);
}

constexpr Round kRounds[4] = {Round::kNearest, Round::kDown, Round::kUp, Round::kZero};
constexpr const char* kRoundNames[4] = {"nearest", "down", "up", "zero"};

struct Sweep {
    bool capcom;
    unsigned bad = 0;
    std::uint64_t compared = 0;
    std::uint64_t digest = 0xCBF29CE484222325ull;

    void Fold(std::uint64_t x) {
        for (int i = 0; i < 8; ++i) {
            digest ^= (x >> (8 * i)) & 0xFF;
            digest *= 0x100000001B3ull;
        }
    }

    void Check(const char* helper, std::uint64_t bits, unsigned mode, unsigned pc, std::uint64_t ours, std::uint64_t x87) {
        ++compared;
        if (ours == x87) return;
        if (bad++ < 20)
            Log("x87_convert MISMATCH: %s of 0x%016" PRIX64 " (%s, precision field %u): ours 0x%016" PRIX64
                ", the x87 0x%016" PRIX64,
                helper, bits, mode < 4 ? kRoundNames[mode] : "caller's", pc, ours, x87);
    }

    // Every helper on one input under precision field `pc`. The input is
    // carried as bits and the x87 loads it from memory, so a signalling NaN
    // reaches the instruction as it is; the helpers take it as a double.
    void One(std::uint64_t bits, unsigned pc, bool fold) {
        const double v = std::bit_cast<double>(bits);
        for (unsigned m = 0; m < 4; ++m) {
            const Round r = kRounds[m];
            const std::uint16_t cw = Word(r, pc);
            const std::uint64_t a16 = static_cast<std::uint64_t>(Fistp16(v, r));
            const std::uint64_t a32 = static_cast<std::uint64_t>(Fistp32(v, r));
            const std::uint64_t a64 = static_cast<std::uint64_t>(Fistp64(v, r));
            const std::uint64_t ar = std::bit_cast<std::uint64_t>(Frndint(v, r));
            Check("Fistp16", bits, m, pc, a16, static_cast<std::uint64_t>(X87Fistp16(bits, cw)));
            Check("Fistp32", bits, m, pc, a32, static_cast<std::uint64_t>(X87Fistp32(bits, cw)));
            Check("Fistp64", bits, m, pc, a64, static_cast<std::uint64_t>(X87Fistp64(bits, cw)));
            Check("Frndint", bits, m, pc, ar, X87Frndint(bits, cw));
            // _ftol ignores the caller's rounding: every caller's word gives Ftol64.
            const std::uint64_t f = static_cast<std::uint64_t>(Ftol64(v));
            const std::uint64_t seq = static_cast<std::uint64_t>(X87FtolSequence(bits, cw));
            Check("Ftol64 (the sequence)", bits, m, pc, f, seq);
            Check("Ftol (the sequence's eax)", bits, m, pc, Ftol(v), static_cast<std::uint32_t>(seq));
            if (capcom) Check("Ftol64 (Capcom's 0x5B9550)", bits, m, pc, f, static_cast<std::uint64_t>(CapcomFtol(bits, cw)));
            if (fold) {
                Fold(a16);
                Fold(a32);
                Fold(a64);
                Fold(ar);
            }
        }
        if (fold) Fold(static_cast<std::uint64_t>(Ftol64(v)));
    }
};

// xorshift64*: the sweep's inputs, by bits, so every build sees the same.
struct Rng {
    std::uint64_t s;
    std::uint64_t Next() {
        s ^= s >> 12;
        s ^= s << 25;
        s ^= s >> 27;
        return s * 0x2545F4914F6CDD1Dull;
    }
    unsigned Below(unsigned n) { return static_cast<unsigned>((Next() >> 32) % n); }
};

// One random input: a fifth each of any bits; near-integers and halves at
// every size up to 2^65; an edge moved a few ulps; denormals and tiny
// normals; and sizes 2^-60..2^66 with any significand.
std::uint64_t Draw(Rng& rng, const std::uint64_t* edges, unsigned count) {
    const std::uint64_t sign = (rng.Next() & 1) ? 0x8000000000000000ull : 0;
    switch (rng.Below(5)) {
    case 0:
        return rng.Next();
    case 1: {
        const unsigned power = rng.Below(68);   // 2^-2 .. 2^65
        const std::uint64_t biased = 1021u + power;
        std::uint64_t fraction = rng.Next() & 0x000FFFFFFFFFFFFFull;
        const int point = 52 - static_cast<int>(biased - 1023);   // fraction bits below the units
        if (point >= 1 && point <= 52) {
            const std::uint64_t below = (std::uint64_t{1} << point) - 1, half = std::uint64_t{1} << (point - 1);
            std::uint64_t low;
            switch (rng.Below(8)) {
            case 0: low = 0; break;              // an integer
            case 1: low = half; break;           // a half
            case 2: low = half - 1; break;       // just below a half
            case 3: low = half + 1; break;       // just above a half
            case 4: low = 1; break;              // just above an integer
            case 5: low = below; break;          // just below the next
            default: low = rng.Next() & below; break;
            }
            fraction = (fraction & ~below) | (low & below);
        }
        return sign | (biased << 52) | fraction;
    }
    case 2: {
        const std::uint64_t base = edges[rng.Below(count)];
        const std::int64_t step = static_cast<std::int64_t>(rng.Below(129)) - 64;
        return base + static_cast<std::uint64_t>(step);
    }
    case 3:
        return sign | (static_cast<std::uint64_t>(rng.Below(3)) << 52) | (rng.Next() & 0x000FFFFFFFFFFFFFull);
    default:
        return sign | (static_cast<std::uint64_t>(963u + rng.Below(127)) << 52) | (rng.Next() & 0x000FFFFFFFFFFFFFull);
    }
}

}  // namespace

unsigned SweepAgainstX87(const std::uint64_t* edges, unsigned count, bool capcom, std::uint64_t seed, unsigned rounds,
                         std::uint64_t* compared, std::uint64_t* digest) {
    // The whole x87 environment - control word and the sticky status flags
    // the conversions set - saved and put back.
    unsigned char env[28];
    __asm__ volatile("fnstenv %0" : "=m"(env));
    Sweep s{capcom};
    // The edges and their neighbours, under each precision: it plays no
    // part in the conversions, and this shows it.
    for (unsigned i = 0; i < count; ++i) {
        for (std::int64_t d = -2; d <= 2; ++d) {
            const std::uint64_t b = edges[i] + static_cast<std::uint64_t>(d);
            for (unsigned pc : {0u, 2u, 3u}) s.One(b, pc, false);
        }
    }
    Rng rng{seed};
    for (unsigned i = 0; i < rounds; ++i) s.One(Draw(rng, edges, count), 2, true);
    __asm__ volatile("fldenv %0" : : "m"(env));
    *compared = s.compared;
    *digest = s.digest;
    return s.bad;
}

}  // namespace bof3::x87
