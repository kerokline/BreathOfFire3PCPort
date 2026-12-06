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

}  // namespace bof3::x87

#endif  // __i386__
