// game/achievements/ra_view.h: the PlayStation-shaped view of memory.
//
// Every number here is one of two kinds. A PlayStation number is the US
// disc's (SLUS-00422) physical address, as RetroAchievements writes it. A PC
// number is Capcom's address in BOF3.exe, a name that Img() turns into a
// place. tools/ra_coverage.py holds the same tables and classifies the set's
// addresses with them; docs/retroachievements-feasibility.md sections 8 and 9
// hold each pair's evidence. Change the two together. A PC address the
// symbol table names is written by its name (<name>_addr); the tool holds the
// number.
#include "game/achievements/ra_view.h"

#include <cstdint>

#include "bof3/symbols.gen.h"
#include "common/image_base.h"
#include "hook/log.h"

namespace bof3 {

namespace {

// ---- The save block (feasibility doc 8; docs/save-editor-spec.md) ---------
// US SLUS_004.22 clears 0x10B0 bytes from 0x801448D8; the PC's block is at
// 0x9039E0 with the same offsets, but for the character records: a field of
// one from +5 on sits 4 bytes later on the PC, and the record's last 4 bytes
// have no PC home.
constexpr std::uint32_t kBlockPsx = 0x1448D8, kBlockLen = 0x10B0;
constexpr image::Va kBlockPc{0x9039E0};
constexpr std::uint32_t kChrOff = 0x90, kChrStride = 0xA4, kChrCount = 8;
// The block's free tail, where the port keeps bytes of its own (the solo
// mark +0x1041, the ranked mark, count and tag +0x1042..+0x104E; Capcom's
// code addresses none of +0x1041..+0x10AB, symbols.toml Solo_ChampionMark).
// The PlayStation holds 0 there, so the view answers 0.
constexpr std::uint32_t kOursFrom = 0x1041, kOursTo = 0x10AC;

// ---- Ranges at one offset: PlayStation base, length, PC base --------------
struct Pair {
    std::uint32_t psx, len;
    image::Va pc;
};
constexpr Pair kPairs[] = {
    // Measured field by field (the tool's PAIRS).
    {0x143B90, 4, image::Va{Game_Mode_addr}},           // Game_Mode u16, its sub-step u16
    {0x143BB0, 1, image::Va{Field_Request_addr}},           // Field_Request
    {0x143F00, 2, image::Va{Game_AreaNumber_addr}},           // Game_AreaNumber
    {0x143F02, 1, image::Va{Field_InputFlags_addr}},           // Field_InputFlags (area descriptor +0x32)
    {0x143F03, 1, image::Va{Area_ZoneId_addr}},           // Area_ZoneId, the zone id
    {0x143F04, 2, image::Va{Area_Previous_addr}},           // the previous area
    {0x143F06, 1, image::Va{Area_PreviousZone_addr}},           // the previous zone
    {0x143F22, 2, image::Va{Field_StepCount_addr}},           // Field_StepCount
    {0x146258, 2, image::Va{Field_ScriptFlags_addr}},           // Field_ScriptFlags u16
    {0x146864, 4, image::Va{0x903848}},           // the four script counters
    {0x1490D8, 16 * 0x20, image::Va{addr::Text_Records}},   // Text_Records (16 x 0x20)
    {0x1462E0, 0x100, image::Va{0x904AA0}},       // battle globals
    {0x146870, 16, image::Va{Scenario_Chapter_addr}},          // Scenario state (live)
    {0x148330, 22 * 0x24, image::Va{WindowRecords_addr}},   // window records (22 x 0x24)
    {0x1DB07C, 4, image::Va{0x675F88}},           // casino: stake / winnings
    {0x1DB0B4, 1, image::Va{Rest4c_Count_addr}},           // casino: cursor / guess row
    {0x1DB0C4, 1, image::Va{Rest4d_Count_addr}},           // casino: slide counter
    {0x1F294D, 1, image::Va{Rest4b_BoardStep_addr}},           // casino: state
    {0x1F294E, 1, image::Va{Rest4c_Step_addr}},           // casino: step
    // From reference shapes, not traced term for term (the tool's RULE_PAIRS;
    // feasibility doc 8i, INFERRED: achievements-round.md C1 item 2).
    {0x1DB080, 0x30, image::Va{0x675F98}},        // casino: cards, guesses, picks
    {0x1DB0B8, 1, image::Va{Rest4c_Cursor_addr}},           // casino: cursor
    {0x1DB0BC, 1, image::Va{Rest4c_Turn_addr}},           // casino: turn
    {0x1DB0C0, 1, image::Va{Rest4c_Lost_addr}},           // casino: lost
};

// ---- Constants: no PC variable (the tool's SYNTH) -------------------------
// The CD loader. The PC loads synchronously (File_LoadDone 0x454810 answers
// 1), so the view answers what the PlayStation holds when a load is done.
struct Synth {
    std::uint32_t psx, len, value;   // `value` little-endian over `len` bytes
};
constexpr Synth kSynth[] = {
    {0x146490, 2, 0x12D},   // the CD watchdog counter: its limit, never 0
    {0x146492, 2, 0},       // the CD retry countdown
    {0x146494, 1, 3},       // the loader's state: 3, done
};

// ---- Records of another stride --------------------------------------------
// The sprite head: the first 0x74 bytes of an effect object, a battle party
// record and an enemy record sit at the same offsets on the PC (records.h
// SpriteHead; the PC's head is 0x80 long, three floats added at +0x74).
constexpr std::uint32_t kHeadLen = 0x74;
// Effect objects: US 0x80143FC8 + 0x74 n, PC Effect_Objects 0x7E11E0 + 0x80 n.
constexpr std::uint32_t kEffectPsx = 0x143FC8, kEffectStride = 0x74, kEffectPcStride = 0x80, kEffectCount = 20;
constexpr image::Va kEffectPc{Effect_Objects_addr};   // 0x7E11E0
// Enemy working records: US 0x801EB630 + 0x118 n, PC 0x93B960 + 0x128 n. An
// offset from +0x7C on is 0x10 later on the PC; +0x74..+0x7B is not paired.
constexpr std::uint32_t kEnemyPsx = 0x1EB630, kEnemyStride = 0x118, kEnemyPcStride = 0x128, kEnemyCount = 8;
constexpr image::Va kEnemyPc{Battle_Enemies_addr};   // 0x93B960
// Battle party actor records: US 0x80145E90 + 0x140 k, PC 0x802D40 + 0x14C k.
// +0x74..+0x78 and +0x118 on are 0xC later on the PC, +0x79..+0x113 0x10
// later; +0x114..+0x117 is the character record's tail, with no PC home.
constexpr std::uint32_t kPartyPsx = 0x145E90, kPartyStride = 0x140, kPartyPcStride = 0x14C, kPartyCount = 3;
constexpr image::Va kPartyPc{Party_Members_addr};   // 0x802D40

enum class Kind { Absent, Place, Value };

struct Answer {
    Kind kind;
    std::uint32_t v;   // Place: the PC address. Value: the byte.
};

constexpr Answer kAbsent{Kind::Absent, 0};
constexpr Answer PcByte(std::uint32_t pc) { return {Kind::Place, pc}; }
constexpr Answer Byte(std::uint32_t value) { return {Kind::Value, value & 0xFFu}; }

constexpr bool In(std::uint32_t a, std::uint32_t base, std::uint32_t len) { return a >= base && a - base < len; }

// One PlayStation byte's answer. The order is the tool's classify().
constexpr Answer Resolve(std::uint32_t a) {
    if (In(a, kBlockPsx, kBlockLen)) {
        const std::uint32_t off = a - kBlockPsx;
        if (In(off, kChrOff, kChrStride * kChrCount)) {
            const std::uint32_t f = (off - kChrOff) % kChrStride;
            if (f < 5) return PcByte(kBlockPc.v + off);
            if (f + 4 >= kChrStride) return kAbsent;
            return PcByte(kBlockPc.v + off + 4);
        }
        if (off >= kOursFrom && off < kOursTo) return Byte(0);
        return PcByte(kBlockPc.v + off);
    }
    for (const Pair& p : kPairs)
        if (In(a, p.psx, p.len)) return PcByte(p.pc.v + (a - p.psx));
    for (const Synth& s : kSynth)
        if (In(a, s.psx, s.len)) return Byte(s.value >> (8 * (a - s.psx)));
    if (In(a, kEffectPsx, kEffectStride * kEffectCount)) {
        const std::uint32_t n = (a - kEffectPsx) / kEffectStride, o = (a - kEffectPsx) % kEffectStride;
        return PcByte(kEffectPc.v + kEffectPcStride * n + o);
    }
    if (In(a, kEnemyPsx, kEnemyStride * kEnemyCount)) {
        const std::uint32_t n = (a - kEnemyPsx) / kEnemyStride, o = (a - kEnemyPsx) % kEnemyStride;
        const std::uint32_t pc = kEnemyPc.v + kEnemyPcStride * n;
        if (o >= 0x7C) return PcByte(pc + o + 0x10);
        if (o < kHeadLen) return PcByte(pc + o);
        return kAbsent;
    }
    if (In(a, kPartyPsx, kPartyStride * kPartyCount)) {
        const std::uint32_t k = (a - kPartyPsx) / kPartyStride, o = (a - kPartyPsx) % kPartyStride;
        const std::uint32_t pc = kPartyPc.v + kPartyPcStride * k;
        if (o < kHeadLen) return PcByte(pc + o);
        if (o <= 0x78 || o >= 0x118) return PcByte(pc + o + 0xC);
        if (o < 0x114) return PcByte(pc + o + 0x10);
        return kAbsent;
    }
    return kAbsent;
}

// The view's own arithmetic, checked where it is written: one sample of each
// rule, as the PC answer's distance from its record's PC base.
constexpr std::uint32_t Off(std::uint32_t a, image::Va base) { return Resolve(a).v - base.v; }
static_assert(Off(kBlockPsx, kBlockPc) == 0);                                   // the block's first byte
static_assert(Off(kBlockPsx + kChrOff + 4, kBlockPc) == kChrOff + 4);           // a character record's +4: the same
static_assert(Off(kBlockPsx + kChrOff + 5, kBlockPc) == kChrOff + 9);           // its +5: 4 later
static_assert(Resolve(kBlockPsx + kChrOff + 0xA0).kind == Kind::Absent);        // its tail: no PC home
static_assert(Off(kBlockPsx + kChrOff + 0xA4, kBlockPc) == kChrOff + 0xA4);     // the second record's +0
static_assert(Off(kBlockPsx + 0x5B0, kBlockPc) == 0x5B0);                       // past the eight records
static_assert(Resolve(kBlockPsx + 0x1042).kind == Kind::Value);                 // the port's own bytes read 0
static_assert(Off(0x143F01, kPairs[2].pc) == 1);                                // Game_AreaNumber's high byte
static_assert(Resolve(0x146491).kind == Kind::Value && Resolve(0x146491).v == 1);   // 0x12D's high byte
static_assert(Off(kEffectPsx + 0x74, kEffectPc) == 0x80);                       // effect object 1
static_assert(Off(kEnemyPsx + 0x118 + 0x7C, kEnemyPc) == 0x128 + 0x8C);         // enemy 1's +0x7C
static_assert(Resolve(kEnemyPsx + 0x74).kind == Kind::Absent);                  // the gap that is not paired
static_assert(Off(kPartyPsx + 0x140 + 0x79, kPartyPc) == 0x14C + 0x89);         // party 1's +0x79
static_assert(Off(kPartyPsx + 0x118, kPartyPc) == 0x124);                       // party 0's +0x118
static_assert(Resolve(kPartyPsx + 0x114).kind == Kind::Absent);
static_assert(Resolve(0x100000).kind == Kind::Absent);

}  // namespace

void RaView_Check() {
    // Every range, as (base, length): none may overlap another, or the order
    // of Resolve's tests would decide an answer without saying so.
    struct Range {
        std::uint32_t base, len;
    };
    Range ranges[sizeof kPairs / sizeof kPairs[0] + sizeof kSynth / sizeof kSynth[0] + 4];
    unsigned n = 0;
    ranges[n++] = {kBlockPsx, kBlockLen};
    ranges[n++] = {kEffectPsx, kEffectStride * kEffectCount};
    ranges[n++] = {kEnemyPsx, kEnemyStride * kEnemyCount};
    ranges[n++] = {kPartyPsx, kPartyStride * kPartyCount};
    for (const Pair& p : kPairs) ranges[n++] = {p.psx, p.len};
    for (const Synth& s : kSynth) ranges[n++] = {s.psx, s.len};
    for (unsigned i = 0; i < n; ++i)
        for (unsigned j = i + 1; j < n; ++j)
            if (ranges[i].base < ranges[j].base + ranges[j].len && ranges[j].base < ranges[i].base + ranges[i].len)
                Fatal("ra_view: the ranges at 0x%06X and 0x%06X overlap", ranges[i].base, ranges[j].base);
}

std::uint32_t RaView_Read(std::uint32_t address, std::uint8_t* buffer, std::uint32_t num_bytes, void*) {
    for (std::uint32_t i = 0; i < num_bytes; ++i) {
        const Answer r = Resolve(address + i);
        switch (r.kind) {
            case Kind::Absent: return i;
            case Kind::Value: buffer[i] = static_cast<std::uint8_t>(r.v); break;
            case Kind::Place: buffer[i] = *Wide(const std::uint8_t*, Img(r.v)); break;
        }
    }
    return num_bytes;
}

}  // namespace bof3
