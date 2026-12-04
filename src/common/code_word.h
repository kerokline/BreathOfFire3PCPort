// Code words as places to call: CodeFn, CodeTarget, OwnCode, CodeSlot32
// (docs/based-image-code-words.md 2.3; docs/based-image-design.md 3, 4).
//
// A code word is a 32-bit word of the game that names a function: a bound
// VA's token (0x7C << 24 | VA, src/hook/bind.cpp), the trap Img(va) of an
// unbound VA, an import slot's thunk, or one of our functions narrowed. The
// game holds, copies, compares, hashes and saves the word by value; a call
// through it goes through one of these helpers, so that the based build - in
// which window + token is a closed range and no row of jumps is written - can
// look the native function up instead (design 4). The value of every word is
// the same on every build.
//
//   CodeFn(T, w)   a code word as a function pointer of type T, to call;
//   CodeTarget(w)  a code word as void*, where a function is passed untyped
//                  (a task entry for Task_Create, Task_Restart);
//   OwnCode(f)     a function of ours as a code word, to store where the game
//                  calls a word (design 6.1's ten live sites);
//   CodeSlot32<T>  the 4-byte cell of a code table of the image (the 26
//                  code-table members of GameData, written by
//                  tools/gen_symbols.py in stage B's unit WB2).
//
// By build:
//
//   32-bit:        macros, the exact tokens of today's casts (CodeFn,
//                  CodeTarget) and Low32 (OwnCode), so the machine code cannot
//                  move (tools/codegen_same.py), as Low32's macro; CodeSlot32
//                  is Slot32.
//   based:         the lookup: CodeLookup, a table of 16-byte buckets over
//                  Capcom's code range, built at start from the bind table,
//                  and the own page (code words design 10.4, 10.5), a miss a
//                  Fatal naming the word before the call; OwnCode, the own
//                  page's token of the function (OwnToken, 10.6). Both are out
//                  of line, in src/hook/bind.cpp.
//   64-bit, not based: the launcher's compile alone (common/image_base.h, at
//                  Fatal): the templates declared, never defined, so a use is
//                  a link error; CodeSlot32 is Slot32. The narrow 64-bit
//                  build's zero-extension went with that build in the
//                  wide-image round's stage D (docs/wide-image-stage-d.md).
//
// Write them unqualified, as Low32 and Wide. T is a pointer type with no
// comma outside parentheses (a macro argument: name it by an alias first);
// w is evaluated once.
#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "common/image_base.h"

namespace bof3 {

template <class T>
struct Slot32;

#if defined(BOF3X_BASED)
// The native function a code word names (src/hook/bind.cpp; code words design
// 10.4): 0 gives null; a bound VA's token its function, through the bucket
// table; DirectSoundCreate's thunk's token the thunk of ours; an own-page
// word its entry in the own table; the trap Img(va) of an unbound VA
// window + word, the no-access .stub, so a call faults there and the reporter
// names the VA. Any other word is a Fatal before the call, naming the word
// (and for a token its VA and [[func]]).
void* CodeLookup(std::uint32_t word);
// The own page's token of a function of ours: assigned on its first call,
// found again on the next; null gives 0; the start-up thread only, at most
// 240 functions (code words design 10.6).
std::uint32_t OwnToken(const void* function);
#endif

#if defined(BOF3X_BASED)
template <class W>
[[gnu::always_inline]] inline void* CodeTargetOf(W w) {
    static_assert(std::is_integral_v<W> || std::is_enum_v<W>, "CodeTarget takes a code word, nothing else");
    return CodeLookup(static_cast<std::uint32_t>(w));
}
template <class T, class W>
[[gnu::always_inline]] inline T CodeFnOf(W w) {
    static_assert(std::is_pointer_v<T> && std::is_function_v<std::remove_pointer_t<T>>,
                  "CodeFn gives a function pointer type; a data word goes through Wide(T, w), an untyped code "
                  "word through CodeTarget(w)");
    static_assert(std::is_integral_v<W> || std::is_enum_v<W>, "CodeFn takes a code word, nothing else");
    return reinterpret_cast<T>(CodeLookup(static_cast<std::uint32_t>(w)));
}
template <class F>
[[gnu::always_inline]] inline std::uint32_t OwnCodeOf(F f, const char* file = __builtin_FILE(),
                                                      unsigned line = __builtin_LINE(),
                                                      const char* function = __builtin_FUNCTION()) {
    static_assert(std::is_pointer_v<F> && std::is_function_v<std::remove_pointer_t<F>>,
                  "OwnCode takes a function of ours (&f); an object goes through Low32");
    (void)file, (void)line, (void)function;
    return OwnToken(reinterpret_cast<const void*>(f));
}
#define CodeTarget(w) (::bof3::CodeTargetOf(w))
#define CodeFn(T, w) (::bof3::CodeFnOf<T>(w))
#define OwnCode(f) (::bof3::OwnCodeOf(f))
#elif UINTPTR_MAX > 0xFFFFFFFFu
// A 64-bit compile that is not based (the launcher): declared, never defined.
template <class W>
void* CodeTargetOf(W w);
template <class T, class W>
T CodeFnOf(W w);
template <class F>
std::uint32_t OwnCodeOf(F f);
#define CodeTarget(w) (::bof3::CodeTargetOf(w))
#define CodeFn(T, w) (::bof3::CodeFnOf<T>(w))
#define OwnCode(f) (::bof3::OwnCodeOf(f))
#else
#define CodeTarget(w) (reinterpret_cast<void*>(static_cast<std::uintptr_t>(w)))
#define CodeFn(T, w) (reinterpret_cast<T>(static_cast<std::uintptr_t>(w)))
#define OwnCode(f) Low32(f)
#endif

// --- A return address in a message (code words shape 9) ---------------------
//
// CallerTag(p): a return address of ours, __builtin_return_address(0), as the
// 32 bits a diagnostic prints or keys on (the draw-order log's caller, the
// text log's, a refusal's message). It is no word of the game and is never
// stored where the game reads one.
//
//   32-bit:        Low32(p), today's tokens and today's value (a macro).
//   based:         our code lies outside the window, where Low32 traps; the
//                  offset into our module (image::g_ownBase), what CallerText
//                  prints as bof3x+offset (crt_rest.cpp). A Fatal past 4 GB of
//                  the module's base, which no return address of ours is.
#if defined(BOF3X_BASED)
[[gnu::always_inline]] inline std::uint32_t CallerTagOf(const void* p) {
    const std::uintptr_t at = reinterpret_cast<std::uintptr_t>(p), base = image::g_ownBase;
    if (at < base || at - base > 0xFFFFFFFFu)
        Fatal("CallerTag: the return address %p is not in our module at 0x%llX (docs/based-image-code-words.md, "
              "shape 9)",
              p, static_cast<unsigned long long>(base));
    return static_cast<std::uint32_t>(at - base);
}
#define CallerTag(p) (::bof3::CallerTagOf(p))
#else
#define CallerTag(p) Low32(p)
#endif

#if defined(BOF3X_BASED)
// --- A shadow harness's key for a function (code words 6.1, "the harnesses'
// stand-in keys") -------------------------------------------------------------
//
// The four fuzz harnesses (area, boss, magic, scenario) list their callees in
// namespace-scope tables whose key is the function's 32-bit address, made by
// the C++ start-up whether or not a fuzz runs. The fuzz runs only in the
// hosted 32-bit build (each harness's Call is a Fatal in the based build), so
// in the based build the key is made and never used to reach a function. The
// 32-bit build keeps Low32 (the harnesses' own KeyOf, unchanged there).
//
//   based: a function in the window (Capcom's, through its Original) its word,
//          as Low32 gives it; one of ours, which lies outside the window, the
//          word 0x90000000 + its offset into our module (image::g_ownBase):
//          distinct for each function, outside the image's range (so a
//          harness's Register still tells ours from Capcom's), and in the
//          window's closed top range (hook/window_layout.h kTop), so a key
//          widened and called faults there and is named. A Fatal for any
//          other address.
[[gnu::always_inline]] inline std::uint32_t HarnessKeyOf(const void* p) {
    if (!p) return 0;
    const std::uintptr_t at = reinterpret_cast<std::uintptr_t>(p), base = image::g_ownBase;
    if (image::g_window && (at >> 32) == (image::g_window >> 32)) return static_cast<std::uint32_t>(at);
    if (base && at >= base && at - base < 0x70000000u) return static_cast<std::uint32_t>(0x90000000u + (at - base));
    Fatal("a shadow harness's key: the function %p lies neither in the window 0x%llX.. nor in our module at 0x%llX "
          "(docs/based-image-code-words.md 6.1)",
          p, static_cast<unsigned long long>(image::g_window), static_cast<unsigned long long>(base));
}
#endif

#if defined(BOF3X_BASED)
// A code table's cell in the based build: the 4-byte token, read as the
// native function by the lookup. A use reads as the pointer, as Slot32's
// (`table[i]()`, `Handler h = table[i]`, `if (cell)`), through Native(). No
// store of a native pointer: a function of ours becomes a word only as
// OwnCode(&f), so a store is spelled `cell.v = OwnCode(&f)` and found by the
// compiler where it is not.
template <class T>
struct CodeSlot32 {
    std::uint32_t v;
    [[gnu::always_inline]] inline T* Native() const {
        return v ? reinterpret_cast<T*>(CodeLookup(v)) : nullptr;
    }
    [[gnu::always_inline]] inline operator T*() const { return Native(); }
    template <class U>
    [[gnu::always_inline]] inline explicit operator U*() const {
        return reinterpret_cast<U*>(Native());
    }
    [[gnu::always_inline]] inline CodeSlot32& operator=(std::nullptr_t) {
        v = 0;
        return *this;
    }
};
static_assert(sizeof(CodeSlot32<void>) == 4 && alignof(CodeSlot32<void>) == 4,
              "CodeSlot32 is the 4-byte word of the image");
#else
template <class T>
using CodeSlot32 = Slot32<T>;
#endif

}  // namespace bof3
