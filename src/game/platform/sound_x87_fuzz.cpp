// BOF3X_SHADOW=sound_x87: the edge seeds of the x87 round's wave X1 for the six
// sound functions whose x87 blocks became double arithmetic (unit X1-s):
// Music_FadeOutStop 0x587B40, Music_FadeIn 0x587BA0, Music_FadeOut 0x587BE0,
// Sound_Tick 0x587C70 (core/sound.cpp), SndBuf_SetVolume 0x5A6C60 and
// Music_SetVolume 0x5A6FB0 (platform/music.cpp). Each against a byte-copy of
// Capcom's, once at start-up, under the game's control word 0x027F only
// (Capcom's code never writes the word, docs/x87-control-word.md 2), on the
// inputs the groups sound and sound_rest seldom or never give
// (docs/x87-yield-round.md 2, "the edge cases"):
//  - frames that a float cannot hold (2^24 + 1 and up), the dword ends, and
//    frames that are negative as Music_FadeIn's signed fidiv reads them;
//  - volumes of every class: signed zeros, denormals, 127 and its neighbours,
//    the float range's ends, infinities, NaNs quiet and signalling of both
//    signs, and random 24-bit significands over the range where 127 - volume
//    rounds in float but not in double;
//  - for Sound_Tick, pairs of NaNs (quiet and signalling, either sign, equal
//    and different significands: which NaN the x87 keeps), inf + -inf, and
//    sums that round;
//  - for the two volumes, the levels whose hundredths lie at and next to a
//    whole number before _ftol's truncation (volume = (k + 10000) * 127 /
//    10000 and its float neighbours), and the levels near 2^31 and 2^63 of
//    hundredths; every SndBuf_SetVolume level in [-2048, 2048] and the dword's
//    ends.
// Nothing below stores an answer of Capcom's: the inputs are made here, and
// every answer comes from the running copy.
#include <cmath>
#include <cstdint>
#include <cstring>

#include "bof3/symbols.gen.h"
#include "game/sound.h"
#include "game/sound_callees.h"
#include "game/sound_st.h"
#include "hook/detour.h"
#include "hook/log.h"

extern "C" int __cdecl Music_FadeOutStopEax(int frames) __asm__("_Music_FadeOutStop");
extern "C" int __cdecl Music_FadeInEax(int frames) __asm__("_Music_FadeIn");
extern "C" int __cdecl Music_FadeOutEax(int frames) __asm__("_Music_FadeOut");

namespace sound_x87 {
namespace {

std::uint32_t Bits(float f) {
    std::uint32_t v;
    std::memcpy(&v, &f, sizeof v);
    return v;
}
float Float(std::uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, sizeof f);
    return f;
}
unsigned short ControlWord() {
    unsigned short cw;
    __asm__ volatile("fnstcw %0" : "=m"(cw));
    return cw;
}
void SetControlWord(unsigned short cw) { __asm__ volatile("fldcw %0" : : "m"(cw)); }

std::uint32_t g_rng = 0x2545F491u;
std::uint32_t Next() {
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 17;
    g_rng ^= g_rng << 5;
    return g_rng;
}

// --- What a call leaves, and the stand-ins that see its calls out ----------
struct Seen {
    std::uint32_t result, volume, step, count, stops, track;
    std::uint32_t set_volume_n, set_volume_bits, pump_n, stop_n, com_n, com_value;
    unsigned short cw;
};
Seen g_seen;

void __cdecl Pump() { ++g_seen.pump_n; }
void __cdecl Stop() { ++g_seen.stop_n; }
void __cdecl SetVolume(float volume) {   // the volume's bits as pushed (a dword in both: no x87 load)
    ++g_seen.set_volume_n;
    g_seen.set_volume_bits = Bits(volume);
}
std::int32_t __stdcall ComSetVolume(void*, std::uint32_t value) {
    ++g_seen.com_n;
    g_seen.com_value = value;
    return 0;
}
std::int32_t __stdcall ComOther(void*) {
    bof3::Fatal("sound_x87: a DirectSound method other than SetVolume was called");
}
void* g_vtable[32];
struct FakeBuffer {
    void* const* vtable;
} g_buffer;

struct Globals {
    float volume, step;
    int count, stops;
    unsigned char track;
    void* buffer;
};
Globals Read() { return {Music_Volume, Music_FadeStep, Music_FadeCount, Music_FadeStops, Music_Track, Music_Buffer}; }
void Write(const Globals& g) {
    Music_Volume = g.volume;   // assignments of floats: SSE moves, the bits kept (a signalling NaN too)
    Music_FadeStep = g.step;
    Music_FadeCount = g.count;
    Music_FadeStops = g.stops;
    Music_Track = g.track;
    Music_Buffer = g.buffer;
}
void SetFloat(float& f, std::uint32_t bits) { std::memcpy(&f, &bits, sizeof f); }

enum Fn : unsigned { kFadeOutStop, kFadeIn, kFadeOut, kTick, kSndBufVolume, kMusicVolume, kCount };
const char* const kNames[kCount] = {"Music_FadeOutStop", "Music_FadeIn", "Music_FadeOut", "Sound_Tick", "SndBuf_SetVolume",
                                    "Music_SetVolume"};
void* g_clone[kCount];
unsigned g_n[kCount], g_bad[kCount];

using Fn0 = void(__cdecl*)();
using FnInt = int(__cdecl*)(int);
using FnFloat = void(__cdecl*)(std::uint32_t);   // a float's bits, pushed as a dword
using FnBuffer = void(__cdecl*)(void*, int);

// One call of Capcom's copy (pass 0) or ours (pass 1) from the same state.
Seen Call(unsigned k, unsigned pass, std::uint32_t volume, std::uint32_t step, std::uint32_t arg) {
    Globals in{};
    SetFloat(in.volume, volume);
    SetFloat(in.step, step);
    in.count = 1 + static_cast<int>(arg & 1);   // Sound_Tick: a step and the count's end both ways
    in.stops = static_cast<int>(arg >> 1 & 1);
    in.track = 0x21;
    in.buffer = &g_buffer;
    Write(in);
    std::memset(&g_seen, 0, sizeof g_seen);
    SetControlWord(0x027F);
    void* const p = pass ? nullptr : g_clone[k];
    switch (k) {
    case kFadeOutStop: g_seen.result = static_cast<std::uint32_t>((p ? reinterpret_cast<FnInt>(p) : &Music_FadeOutStopEax)(static_cast<int>(arg))); break;
    case kFadeIn: g_seen.result = static_cast<std::uint32_t>((p ? reinterpret_cast<FnInt>(p) : &Music_FadeInEax)(static_cast<int>(arg))); break;
    case kFadeOut: g_seen.result = static_cast<std::uint32_t>((p ? reinterpret_cast<FnInt>(p) : &Music_FadeOutEax)(static_cast<int>(arg))); break;
    case kTick: (p ? reinterpret_cast<Fn0>(p) : &Sound_Tick)(); break;
    case kSndBufVolume: (p ? reinterpret_cast<FnBuffer>(p) : &SndBuf_SetVolume)(&g_buffer, static_cast<int>(arg)); break;
    default:
        if (p) reinterpret_cast<FnFloat>(p)(volume);
        else Music_SetVolume(Float(volume));
        break;
    }
    g_seen.cw = ControlWord();
    const Globals out = Read();
    g_seen.volume = Bits(out.volume);
    g_seen.step = Bits(out.step);
    g_seen.count = static_cast<std::uint32_t>(out.count);
    g_seen.stops = static_cast<std::uint32_t>(out.stops);
    g_seen.track = out.track;
    return g_seen;
}

void One(unsigned k, std::uint32_t volume, std::uint32_t step, std::uint32_t arg) {
    const Seen theirs = Call(k, 0, volume, step, arg);
    const Seen ours = Call(k, 1, volume, step, arg);
    ++g_n[k];
    if (std::memcmp(&theirs, &ours, sizeof theirs) != 0) {
        if (++g_bad[k] <= 6)
            bof3::Log("shadow      sound_x87 MISMATCH: %s volume %08X step %08X arg %08X: volume %08X / %08X, step %08X / %08X, "
                      "result %08X / %08X, set_volume %08X x%u / %08X x%u, com %08X x%u / %08X x%u",
                      kNames[k], volume, step, arg, theirs.volume, ours.volume, theirs.step, ours.step, theirs.result,
                      ours.result, theirs.set_volume_bits, theirs.set_volume_n, ours.set_volume_bits, ours.set_volume_n,
                      theirs.com_value, theirs.com_n, ours.com_value, ours.com_n);
    }
}

// --- The inputs --------------------------------------------------------------
const std::uint32_t kFrames[] = {0u,          1u,          2u,          3u,          7u,          10u,         0x7Fu,
                                 0x00FFFFFFu, 0x01000000u, 0x01000001u, 0x01000003u, 0x02000005u, 0x12345679u, 0x7FFFFFC1u,
                                 0x7FFFFFFFu, 0x80000000u, 0x80000001u, 0x9E3779B9u, 0xFFFFFFFDu, 0xFFFFFFFFu};
const std::uint32_t kVolumes[] = {
    0x00000000u, 0x80000000u, 0x00000001u, 0x80000001u, 0x007FFFFFu, 0x00800000u, 0x42FE0000u, 0x42FDFFFFu, 0x42FE0001u,
    0x42FE8000u, 0x3F800000u, 0xBF800000u, 0x427E0000u, 0x7F7FFFFFu, 0xFF7FFFFFu, 0x7F800000u, 0xFF800000u, 0x7FC00000u,
    0xFFC00000u, 0x7FC12345u, 0x7FA00000u, 0xFFA00001u, 0x7F800001u, 0x0DA24260u, 0x3C010204u, 0x33800000u,
};
// A float of 24 random significand bits at 2^e.
std::uint32_t Random24(int e) { return (static_cast<std::uint32_t>(127 + e) << 23) | (Next() & 0x7FFFFFu) | (Next() & 0x80000000u); }
std::uint32_t AnyVolume() {
    switch (Next() % 4) {
    case 0: return kVolumes[Next() % (sizeof kVolumes / sizeof kVolumes[0])];
    case 1: return Random24(static_cast<int>(Next() % 41) - 30);   // 2^-30 .. 2^10: 127 - v inexact in float
    case 2: return Next();
    default: return Random24(static_cast<int>(Next() % 254) - 126);
    }
}
std::uint32_t AnyFrames() { return Next() % 3 ? kFrames[Next() % (sizeof kFrames / sizeof kFrames[0])] : Next(); }
// A NaN: sign, quiet bit and fraction from the bits given (never an infinity).
std::uint32_t Nan(std::uint32_t r) { return 0x7F800000u | (r & 0x807FFFFFu) | ((r & 0x3FFFFFu) == 0 ? 1u : 0u); }

void Fades() {
    for (unsigned k : {kFadeOutStop, kFadeIn, kFadeOut}) {
        for (std::uint32_t f : kFrames)
            for (std::uint32_t v : kVolumes) One(k, v, 0, f);
        for (unsigned i = 0; i < 20000; ++i) One(k, AnyVolume(), 0, AnyFrames());
    }
}

void Ticks() {
    for (std::uint32_t a : kVolumes)
        for (std::uint32_t b : kVolumes)
            for (std::uint32_t arg = 0; arg < 4; ++arg) One(kTick, a, b, arg);
    for (unsigned i = 0; i < 20000; ++i) {
        const std::uint32_t r = Next(), s = Next();
        std::uint32_t step, volume;
        switch (i % 4) {
        case 0: step = Nan(r), volume = Nan(s); break;                                          // two NaNs
        case 1: step = Nan(r), volume = (Nan(s) & 0x807FFFFFu) | (step & 0x7FFFFFFFu); break;   // same significand
        case 2: step = AnyVolume(), volume = AnyVolume(); break;
        default: step = Random24(static_cast<int>(r % 30) - 20), volume = Random24(static_cast<int>(s % 8)); break;   // sums that round
        }
        One(kTick, volume, step, Next());
    }
}

// The level whose hundredths are k + 10000 before the subtraction: k + 10000
// = level * 10000 / 127, so level = (k + 10000) * 127 / 10000.
void Volumes() {
    for (int level = -2048; level <= 2048; ++level) One(kSndBufVolume, 0, 0, static_cast<std::uint32_t>(level));
    for (std::uint32_t level : {0x7FFFFFFFu, 0x80000000u, 0x80000001u, 0xFFFFFFFFu, 0x40000000u, 0x0001A5E0u})
        One(kSndBufVolume, 0, 0, level);
    for (unsigned i = 0; i < 20000; ++i) One(kSndBufVolume, 0, 0, Next());

    for (std::uint32_t v : kVolumes) One(kMusicVolume, v, 0, 0);
    auto around = [](double level) {
        const float f = static_cast<float>(level);
        std::uint32_t b = Bits(f);
        for (int d = -2; d <= 2; ++d) One(kMusicVolume, b + static_cast<std::uint32_t>(d), 0, 0);
    };
    for (int k = -10010; k <= 2100; ++k) around((k + 10000.0) * 127.0 / 10000.0);
    for (double edge : {2147483648.0, 9223372036854775808.0, 4294967296.0}) {
        around((edge + 10000.0) * 127.0 / 10000.0);
        around((-edge + 10000.0) * 127.0 / 10000.0);
    }
    for (unsigned i = 0; i < 20000; ++i) One(kMusicVolume, i % 2 ? AnyVolume() : Bits(static_cast<float>(Next() % 0x40000) / 2048.0f), 0, 0);
}

}  // namespace

void SelfTest() {
    // Copies of Capcom's six: the fades call nothing; Sound_Tick's three calls
    // (Music_Pump, Music_SetVolume, Music_Stop) go to the stand-ins; the two
    // volumes keep their call of the CRT's _ftol 0x5B9550 (plain x87).
    const bof3::CloneCall tick_calls[] = {{0x00, reinterpret_cast<const void*>(&Pump), 0x5A7230},
                                          {0x26, reinterpret_cast<const void*>(&SetVolume), 0x5A6FB0},
                                          {0x44, reinterpret_cast<const void*>(&Stop), 0x5A7050}};
    const bof3::CloneCall sndbuf_calls[] = {{0x22, nullptr, 0x5B9550}};
    const bof3::CloneCall music_calls[] = {{0x24, nullptr, 0x5B9550}};
    g_clone[kFadeOutStop] = bof3::CloneOriginal("Music_FadeOutStop", 0x587B40, 0x38);
    g_clone[kFadeIn] = bof3::CloneOriginal("Music_FadeIn", 0x587BA0, 0x36);
    g_clone[kFadeOut] = bof3::CloneOriginal("Music_FadeOut", 0x587BE0, 0x32);
    g_clone[kTick] = bof3::CloneOriginal("Sound_Tick", 0x587C70, 0x51, tick_calls, 3);
    g_clone[kSndBufVolume] = bof3::CloneOriginal("SndBuf_SetVolume", 0x5A6C60, 0x2F, sndbuf_calls, 1);
    g_clone[kMusicVolume] = bof3::CloneOriginal("Music_SetVolume", 0x5A6FB0, 0x31, music_calls, 1);
    for (void*& slot : g_vtable) slot = reinterpret_cast<void*>(&ComOther);
    g_vtable[sound::kSetVolume / 4] = reinterpret_cast<void*>(&ComSetVolume);
    g_buffer.vtable = g_vtable;

    // Ours with every switch of the layer off and the stand-ins in its seam.
    const Globals saved = Read();
    const unsigned short cw_saved = ControlWord();
    const sound::Callees g_saved = sound::g;
    const std::uint32_t per_frame = sound::g_fade_per_frame, unseen = sound::g_stop_unseen;
    const std::uint8_t cuts = sound_st::g_stop_cuts;
    sound::g.music_pump = &Pump;
    sound::g.music_set_volume = &SetVolume;
    sound::g.music_stop = &Stop;
    sound::g_fade_per_frame = 0;
    sound_st::g_stop_cuts = 0;

    Fades();
    Ticks();
    Volumes();

    sound::g = g_saved;
    sound::g_fade_per_frame = per_frame;
    sound::g_stop_unseen = unseen;
    sound_st::g_stop_cuts = cuts;
    Write(saved);
    SetControlWord(cw_saved);
    unsigned n = 0, bad = 0;
    for (unsigned k = 0; k < kCount; ++k) n += g_n[k], bad += g_bad[k];
    bof3::Log("shadow      sound_x87 self-test, cw 027F: %u inputs (Music_FadeOutStop %u, Music_FadeIn %u, Music_FadeOut %u, "
              "Sound_Tick %u, SndBuf_SetVolume %u, Music_SetVolume %u), %u MISMATCHES (%u %u %u %u %u %u)",
              n, g_n[0], g_n[1], g_n[2], g_n[3], g_n[4], g_n[5], bad, g_bad[0], g_bad[1], g_bad[2], g_bad[3], g_bad[4],
              g_bad[5]);
    if (bad) bof3::Fatal("the sound functions' x87 rewrites differ from the original in %u of %u self-test inputs", bad, n);
}

}  // namespace sound_x87
