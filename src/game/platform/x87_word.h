// The x87 control word, in the i386 build alone (docs/x87-control-word.md 3.1
// and 9; the x87 round's wave X4).
//
// What of ours reads or sets it exists only beside Capcom's i386 code:
//
// - The hosted shadow's scaffolding (rows 1 to 13 of the record's table). A
//   SelfTest saves the thread's word, sets the game's word around a byte-copy
//   of Capcom's function, and puts the saved word back before ours runs; ours
//   never runs under the set word. gte.cpp's live shadow counts the word at
//   each call of two GTE functions. Off i386 there is no shadow
//   (hook/detour.h: WantsShadow is a constant false).
// - The one-time check of docs/x87-yield-round.md 8.5 (BOF3X_X87CW): the word
//   read at the entry of a sample of the round's rewritten functions.
//
// Off i386 this header is empty: x86-64 computes the game in SSE and ARM64 has
// no x87. Each use is spelled under `#if defined(__i386__)` at its site, so an
// unoptimised build of another target compiles without it.
#pragma once

#if defined(__i386__)

namespace bof3::x87 {

// The game's word: 53-bit precision, round to nearest, every exception masked.
// Measured on Capcom's main thread and on 11,272,192 live calls
// (docs/crt-startup.md 4.1, docs/psx-library-layer.md 3); no code of Capcom's
// image sets another for longer than _ftol's one fistp (docs/x87-control-word.md
// 2.1).
constexpr unsigned short kGameControlWord = 0x027F;

inline unsigned short GetControlWord() {
    unsigned short cw;
    __asm__("fnstcw %0" : "=m"(cw));
    return cw;
}
inline void SetControlWord(unsigned short cw) { __asm__("fldcw %0" : : "m"(cw)); }

// --- BOF3X_X87CW=1: the one-time check (docs/x87-control-word.md 9) ---------
// The word read at the entry of one function of each kind the round rewrote:
// Math_Ratan2 (wave X1, gte.cpp), a Direct3D draw handler (X1, d3d.cpp), the
// sound tick (X1, sound.cpp) and an effect's draw (X2, effect_kind_51.cpp).
// Each reading is counted; the first that is not kGameControlWord is logged at
// once with the word, the function and Frame_Counter; a summary of the counts
// is logged at every power of two of readings, once a minute by the clock, and
// at the hosted DLL's end (the exe host and a killed game end without it).
// A diagnostic: it changes nothing the game computes.
enum class Sampled : unsigned { Math_Ratan2, D3d_DrawPolyFT4, Sound_Tick, EffectTrail_DrawCap, Count };

// True until the first sampled call has read BOF3X_X87CW, then whether it is
// on (gte.cpp): so the switch works whichever module's code runs first, a
// self-test before any inject included.
extern bool g_word_check;
void WordCheckRead(Sampled at);   // gte.cpp
void WordCheckEnd();              // gte.cpp: the counts once more, from the hosted DLL's two exits (hook/dllmain.cpp)

// At a sampled function's entry. With the switch off: one load and one branch,
// not taken.
[[gnu::always_inline]] inline void WordCheck(Sampled at) {
    if (__builtin_expect(g_word_check, false)) WordCheckRead(at);
}

}  // namespace bof3::x87

#endif  // __i386__
