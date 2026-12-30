// The register entries' aarch64 asm, run with no game (docs/arm64-linux-round.md
// 1.3 row 4; wave A1, unit A1-e). src/game/register_entry_aarch64.h holds the
// three templates the game's naked entries use on aarch64: the jump through
// SoundRest_g (core/sound.cpp's three), the tail jump through a chapter's
// call table (field/field_6.cpp's Scenario_CallA and Scenario_CallB) and
// Cfg_Load's frame (platform/magic_080.cpp). This probe instantiates the same
// text with stand-ins for the game's symbols and checks, on the processor:
//
//   1. the table jump: every argument register (x0..x7, d0..d7), the stack
//      arguments and the result reach and leave the target as they were;
//   2. the scenario call: the chapter byte, the table word and the entry
//      word read from the image's and the window's places as the x86-64 arm
//      reads them (a negative chapter too); the lookup handed the entry's
//      word; the target sees w0 = n & 0xFF and every other argument - x1..x7,
//      d0..d7, two on the stack and x8 (a returned struct) - as the caller
//      passed it, though the lookup writes x1..x17 and v0..v7, v16..v31;
//   3. Cfg_Load's frame: 16-aligned at sp, the saved fp at frame + 0x40, the
//      return address at frame + 0x48, the caller's sp at frame + 0x50, and
//      the 0x3C bytes the body writes leave the return intact.
//
// aarch64 Linux only (the templates are ELF aarch64). Build and run on the Pi,
// with the game's flags, at -O0 and -O2:
//
//   clang++ -std=c++20 -O2 -ffp-contract=off -fsigned-char -I src \
//       tools/probes/register_entry_probe.cpp -o register_entry_probe && ./register_entry_probe
//
// It prints one line a check and "register_entry_probe: all N checks passed"
// (exit 0), or the failures (exit 1). What it does not show: that the game's
// files use these templates with the right operands (the offsets and VAs are
// the game's, read in its files), and anything of the bodies.
#if !defined(__aarch64__)
#error "register_entry_probe: aarch64 only (src/game/register_entry_aarch64.h)"
#endif

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "game/register_entry_aarch64.h"

namespace {

int g_checks = 0, g_failed = 0;
void Check(bool ok, const char* what) {
    ++g_checks;
    if (!ok) ++g_failed;
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
}

// What a target saw.
struct Seen {
    std::uint64_t x[8];
    double d[8];
    std::uint64_t s0, s1;
    int calls;
} g_seen;

constexpr std::uint64_t kX[8] = {0x1111111111111111ull, 0x2222222222222222ull, 0x3333333333333333ull,
                                 0x4444444444444444ull, 0x5555555555555555ull, 0x6666666666666666ull,
                                 0x7777777777777777ull, 0x8888888888888888ull};
constexpr double kD[8] = {1.5, -2.25, 3.125, -4.0625, 5e10, -6e-10, 7.75, -8.5};
constexpr std::uint64_t kS0 = 0xA5A5A5A5A5A5A5A5ull, kS1 = 0x5A5A5A5A5A5A5A5Aull;

using Wide = std::uint64_t (*)(std::uint64_t, std::uint64_t, std::uint64_t, std::uint64_t, std::uint64_t,
                               std::uint64_t, std::uint64_t, std::uint64_t, double, double, double, double, double,
                               double, double, double, std::uint64_t, std::uint64_t);

std::uint64_t Record(std::uint64_t x0, std::uint64_t x1, std::uint64_t x2, std::uint64_t x3, std::uint64_t x4,
                     std::uint64_t x5, std::uint64_t x6, std::uint64_t x7, double d0, double d1, double d2, double d3,
                     double d4, double d5, double d6, double d7, std::uint64_t s0, std::uint64_t s1) {
    const std::uint64_t x[8] = {x0, x1, x2, x3, x4, x5, x6, x7};
    const double d[8] = {d0, d1, d2, d3, d4, d5, d6, d7};
    std::memcpy(g_seen.x, x, sizeof x);
    std::memcpy(g_seen.d, d, sizeof d);
    g_seen.s0 = s0;
    g_seen.s1 = s1;
    ++g_seen.calls;
    return x0 ^ 0xFEEDFACECAFEBEEFull;
}

bool SawAllBut0() {
    bool ok = g_seen.s0 == kS0 && g_seen.s1 == kS1;
    for (int i = 1; i < 8; ++i) ok = ok && g_seen.x[i] == kX[i];
    for (int i = 0; i < 8; ++i) ok = ok && g_seen.d[i] == kD[i];
    return ok;
}

// A struct returned through x8 (AAPCS64: larger than 16 bytes).
struct Big {
    std::uint64_t a, b, c, w0;
};
Big RecordBig(std::uint32_t w0, std::uint64_t x1) {
    ++g_seen.calls;
    g_seen.x[0] = w0;
    g_seen.x[1] = x1;
    return Big{0x0102030405060708ull, x1, 0x1112131415161718ull, w0};
}

}  // namespace

// ---- the game's symbols, stood in --------------------------------------------
extern "C" {
void* SoundRest_g[6];                 // core/sound.cpp's callee table: 8-byte slots
std::uintptr_t Bof3_ImageAt;          // common/image_base.h: the image's place
std::uintptr_t Bof3_Window;           // the window's place
std::uint32_t g_lookup_word;          // what the lookup was handed
void* g_lookup_target;
std::uint64_t g_expect_lr, g_entry_sp; // Cfg_Load's caller, below
unsigned char* g_frame;
std::uint64_t g_saved_fp, g_saved_lr;

// The lookup writes every temporary and argument register it may: the entry
// must have kept the caller's.
void* Scenario_CodeLookup(std::uint32_t word) {
    g_lookup_word = word;
    asm volatile(
        "mov x1, #0xBAD1\n\tmov x2, #0xBAD2\n\tmov x3, #0xBAD3\n\tmov x4, #0xBAD4\n\tmov x5, #0xBAD5\n\t"
        "mov x6, #0xBAD6\n\tmov x7, #0xBAD7\n\tmov x8, #0xBAD8\n\tmov x9, #0xBAD9\n\tmov x10, #0xBADA\n\t"
        "mov x11, #0xBADB\n\tmov x12, #0xBADC\n\tmov x13, #0xBADD\n\tmov x14, #0xBADE\n\tmov x15, #0xBADF\n\t"
        "mov x16, #0xBAE0\n\tmov x17, #0xBAE1\n\t"
        "movi v0.2d, #0xFFFFFFFFFFFFFFFF\n\tmovi v1.2d, #0xFFFFFFFFFFFFFFFF\n\tmovi v2.2d, #0xFFFFFFFFFFFFFFFF\n\t"
        "movi v3.2d, #0xFFFFFFFFFFFFFFFF\n\tmovi v4.2d, #0xFFFFFFFFFFFFFFFF\n\tmovi v5.2d, #0xFFFFFFFFFFFFFFFF\n\t"
        "movi v6.2d, #0xFFFFFFFFFFFFFFFF\n\tmovi v7.2d, #0xFFFFFFFFFFFFFFFF\n\tmovi v16.2d, #0xFFFFFFFFFFFFFFFF\n\t"
        "movi v31.2d, #0xFFFFFFFFFFFFFFFF" ::
            : "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16",
              "x17", "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7", "v16", "v31", "memory");
    return g_lookup_target;
}

void Shell_CfgLoadFrame(unsigned char* frame) {
    g_frame = frame;
    std::memcpy(&g_saved_fp, frame + 0x40, 8);
    std::memcpy(&g_saved_lr, frame + 0x48, 8);
    std::memset(frame, 0xCC, 0x3C);   // the body owns the 0x3C bytes
}
}

// ---- the entries, as the game's files write them ------------------------------
extern "C" __attribute__((naked)) void TableJump16(void) {
    __asm__ volatile(BOF3_A64_TABLE_JUMP(SoundRest_g) : : "i"(2 * sizeof(void*)));
}
extern "C" __attribute__((naked)) void ScenarioCall(unsigned) {
    asm(BOF3_A64_SCENARIO_CALL
        :
        : "i"(0x8034E0 & 0xFFFF), "i"(0x8034E0 >> 16), "i"(0x660B84 & 0xFFFF), "i"(0x660B84 >> 16));
}
extern "C" __attribute__((naked)) void Cfg_Load(void) {
    asm(BOF3_A64_CFG_FRAME(Shell_CfgLoadFrame));
}
// Cfg_Load's caller: records the sp it calls with and the return address.
extern "C" __attribute__((naked)) void CallCfgLoad(void) {
    asm("stp x29, x30, [sp, #-16]!\n\t"
        "mov x29, sp\n\t"
        "adrp x9, g_expect_lr\n\t"
        "adr x10, 1f\n\t"
        "str x10, [x9, :lo12:g_expect_lr]\n\t"
        "adrp x9, g_entry_sp\n\t"
        "mov x10, sp\n\t"
        "str x10, [x9, :lo12:g_entry_sp]\n\t"
        "bl Cfg_Load\n"
        "1:\n\t"
        "ldp x29, x30, [sp], #16\n\t"
        "ret");
}

int main() {
    char line[160];

    // 1. The table jump.
    SoundRest_g[2] = reinterpret_cast<void*>(&Record);
    g_seen = {};
    const std::uint64_t r = reinterpret_cast<Wide>(&TableJump16)(kX[0], kX[1], kX[2], kX[3], kX[4], kX[5], kX[6], kX[7],
                                                                kD[0], kD[1], kD[2], kD[3], kD[4], kD[5], kD[6], kD[7],
                                                                kS0, kS1);
    Check(g_seen.calls == 1 && g_seen.x[0] == kX[0] && SawAllBut0(), "table jump: x0..x7, d0..d7, two stack arguments");
    Check(r == (kX[0] ^ 0xFEEDFACECAFEBEEFull), "table jump: the target's result");

    // 2. The scenario call. The image: Scenario_Chapter at +0x8034E0, the chapter
    // tables at +0x660B84; the window: the call tables' words are places in it.
    const std::size_t kImage = 0x8034E0 + 0x100;
    auto* image = static_cast<unsigned char*>(std::calloc(kImage, 1));
    static std::uint32_t tables[2][0x100];
    const std::uintptr_t window = reinterpret_cast<std::uintptr_t>(&tables[0][0]) - 0x10000;
    Bof3_ImageAt = reinterpret_cast<std::uintptr_t>(image);
    Bof3_Window = window;
    const signed char chapters[] = {0, 3, -1};
    const std::uint32_t ns[] = {0, 1, 0x1FF, 0xFFFFFF03u, 0x80};
    for (signed char ch : chapters) {
        image[0x8034E0] = static_cast<unsigned char>(ch);
        const std::uint32_t place = 0x10000 + static_cast<std::uint32_t>((ch & 1) * sizeof tables[0]);
        std::uint32_t word = place;
        std::memcpy(image + 0x660B84 + 4 * ch, &word, 4);   // ch -1 reads below the table, as the x86 arms do
        for (std::uint32_t n : ns) {
            const std::uint32_t entry_word = 0x00500000u + (n & 0xFF) * 0x10 + static_cast<unsigned>(ch & 0xF);
            tables[ch & 1][n & 0xFF] = entry_word;
            g_lookup_target = reinterpret_cast<void*>(&Record);
            g_lookup_word = 0;
            g_seen = {};
            const std::uint64_t got = reinterpret_cast<Wide>(&ScenarioCall)(
                0xDEADBEEF00000000ull | n, kX[1], kX[2], kX[3], kX[4], kX[5], kX[6], kX[7], kD[0], kD[1], kD[2], kD[3],
                kD[4], kD[5], kD[6], kD[7], kS0, kS1);
            std::snprintf(line, sizeof line, "scenario call: chapter %d, n 0x%X: the word 0x%X looked up, w0 0x%llX, the rest kept",
                          ch, n, entry_word, static_cast<unsigned long long>(g_seen.x[0]));
            Check(g_lookup_word == entry_word && g_seen.calls == 1 && g_seen.x[0] == (n & 0xFF) && SawAllBut0() &&
                      got == ((n & 0xFF) ^ 0xFEEDFACECAFEBEEFull),
                  line);
        }
    }
    // x8: a struct the target returns through the caller's pointer.
    {
        image[0x8034E0] = 3;
        tables[1][7] = 0x00512345u;
        g_lookup_target = reinterpret_cast<void*>(&RecordBig);
        g_seen = {};
        const Big b = reinterpret_cast<Big (*)(std::uint32_t, std::uint64_t)>(&ScenarioCall)(0x307, kX[1]);
        Check(g_lookup_word == 0x00512345u && b.a == 0x0102030405060708ull && b.b == kX[1] &&
                  b.c == 0x1112131415161718ull && b.w0 == 7,
              "scenario call: x8, a struct returned through the caller's pointer");
    }
    std::free(image);

    // 3. Cfg_Load's frame.
    g_frame = nullptr;
    CallCfgLoad();
    const auto f = reinterpret_cast<std::uintptr_t>(g_frame);
    Check(f != 0 && f % 16 == 0, "cfg frame: at sp, 16-aligned");
    Check(g_saved_lr == g_expect_lr, "cfg frame: the return address at frame + 0x48");
    Check(f + 0x50 == g_entry_sp && g_saved_fp == g_entry_sp, "cfg frame: the caller's sp at frame + 0x50, its fp at + 0x40");

    if (g_failed) {
        std::printf("register_entry_probe: %d of %d checks failed\n", g_failed, g_checks);
        return 1;
    }
    std::printf("register_entry_probe: all %d checks passed\n", g_checks);
    return 0;
}
