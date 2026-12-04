// The image's base and the helpers that turn one of Capcom's addresses
// into a place (docs/relocatable-image-design.md 2).
//
// Every address in our source is written as Capcom's address, a VA in the
// frame BOF3.exe was linked in: symbols.toml, the docs, the recipes and the
// logs all speak it. A VA is a NAME. It becomes a place only through one of
// these helpers:
//
//   Img(va)   a place in the image's data (.rdata, .data, .bss, .pool);
//   Code(va)  a place to call or jump to in the image's code.
//
// and a code word known only at run time - a VA or a word the game holds -
// becomes one through CodePlace(word).
//
// Stage B of the relocatable-image round (docs/relocatable-image-round.md 3)
// wrote every place through these helpers while they were consteval
// identities, so the machine code stayed the same (tools/codegen_same.py).
// Stage C makes ImageBase() a run-time value in both hosts (design 1.4): the
// helpers are inline functions of it, and a place is no longer a constant
// expression - a table of places is initialised at run time, and a VA kept
// for a constant context (a case label, a static_assert, an asm "i" operand)
// stays a name. Stage C1 moved the stub page with the image (mode S); stage
// C2 binds code words to our functions (mode B, design 4.4), and the stub
// page is a no-access trap: Code is the bind table's lookup in bof3x.exe.
//
// Header-only and free of Windows: the generated symbol header includes it,
// and so does the launcher (src/launcher/exe_image.cpp).
#pragma once

#include <cstddef>
#include <cstdint>
#include <new>
#include <type_traits>

// The based image (docs/based-image-design.md; IDEAS I53, road (B)): the
// game's words stay 32 bits and name places in a 4 GB window that lies
// anywhere, so a word becomes a place as window + word. BOF3X_BASED is that
// build: the compile-only preset linux-x86_64-based today
// (docs/wide-image-stage-b.md, call 3), linked and run from stage C. Only a
// 64-bit build can be based.
#if defined(BOF3X_BASED) && UINTPTR_MAX <= 0xFFFFFFFFu
#error "BOF3X_BASED is a 64-bit build: the 32-bit build's words are its addresses (docs/based-image-design.md 3)"
#endif
#if defined(BOF3X_BASED)
#include "common/asm_name.h"   // image::g_window's and g_imageAt's names for the asm (below)
#endif

namespace bof3 {

namespace image {
// The base BOF3.exe was linked at: the frame every VA is written in, for
// ever. Not the base the image runs at - that is ImageBase(). The design
// (docs/relocatable-image-design.md 2.2) calls it kLinkedBase; it keeps the
// name it already had, so the source has one name for it (RA1's census
// found two already: this and exe_layout::kImageBase, the executable's
// header value). The generated header checks symbols.toml's image_base
// against it.
inline constexpr std::uint32_t kBase = 0x400000;
}  // namespace image

// Where the image is (design 1.4): a run-time value in both hosts, since one
// bof3x.dll serves both. Hosted it reads 0x400000 (BOF3.exe is fixed there);
// in the exe host, wherever bof3x.exe's header put it - 0x400000 for the
// player's executable, another base for a developer's (make_exe.py
// --image-base, the launcher's BOF3X_IMAGEBASE). It is the main module's
// base, what GetModuleHandle(nullptr) answers, read from the process
// environment block - x86: fs:0x30 holds the PEB, ImageBaseAddress at +8;
// x86-64: gs:0x60 holds the PEB, ImageBaseAddress at +0x10
// (docs/x64-build-design.md 8) - valid from before any DLL initialises, so
// also in the namespace-scope tables built from places that run in the DLL's
// CRT start-up, before DllMain - with no variable to set first and no test of
// one at each of the ~17,000 places. The asm is not volatile and touches no
// memory the compiler knows of, so a function reads it once (the value never
// changes in a process's life). A 32-bit value on every host: the image lies
// below 16 MB (host.cpp), and the 64-bit bof3x.exe is a fixed-base PE32+ the
// loader maps at 0x400000 or not at all (no .reloc, no DYNAMIC_BASE;
// x64-build-design.md 1), so the narrowing loses nothing. DetectHost checks
// it against GetModuleHandle(nullptr), the hosts' identities and the 16 MB
// window (host_win32.cpp, host.cpp). The launcher, which includes this header
// through the generated one, never places an address.
//
// Off Windows (docs/linux-round.md, "R3", found on the way): no process
// environment block holds the image's base - fs and gs are the thread
// pointer's there - so ImageBase() reads a variable the start-up sets once,
// by SetImageBase, when it has mapped the image; a read before that is a
// Fatal (host.cpp). The places built at namespace scope run before main, so
// that start-up sets it ahead of them. The Windows spelling below is the one
// it always had: its machine code is unchanged (tools/codegen_same.py).
//
// The based build reads the variable on Windows too (docs/based-image-design.md
// 3.3, item 2): the based bof3x.exe is not the image - the image lies in the
// window, at its word base 0x400000 or BOF3X_IMAGEBASE, which the start-up
// sets (hook/exe_window_win32.cpp, bof3x.dll's .CRT$XCB entry) before any
// initialiser - so the PEB's main-module base is not ImageBase() there.
#if defined(_WIN32) && !defined(BOF3X_BASED)
[[gnu::always_inline]] inline std::uint32_t ImageBase() {
#if defined(__i386__)
    std::uint32_t base;
    asm("movl %%fs:0x30, %0\n\t"
        "movl 8(%0), %0"
        : "=r"(base));
    return base;
#elif defined(__x86_64__)
    std::uintptr_t peb;
    asm("movq %%gs:0x60, %0" : "=r"(peb));
    std::uintptr_t base;
    asm("movq 0x10(%1), %0" : "=r"(base) : "r"(peb));
    return static_cast<std::uint32_t>(base);   // checked by SetHost (host.cpp)
#else
#error "ImageBase: no PEB read for this architecture (docs/x64-build-design.md 8)"
#endif
}
#else
namespace image {
// The base the start-up mapped the image at; 0 until SetImageBase.
extern std::uint32_t g_runBase;
// The Fatal for a read before SetImageBase (host.cpp).
[[noreturn]] void ImageBaseUnset();
// The engine's own module's base, the ELF's load address: what the PE
// linker's __ImageBase is on Windows (the DLL's own base), for a message that
// names an address of ours as module + offset (crt_rest.cpp). Set once by the
// start-up (exe_host_posix.cpp, step 5; the based Windows build's
// exe_window_win32.cpp, &__ImageBase); 0 until then.
extern std::uintptr_t g_ownBase;
}  // namespace image

// Once, by the start-up, before anything places an address: a second call
// with another base, or a base of 0, is a Fatal (host.cpp).
void SetImageBase(std::uint32_t base);

[[gnu::always_inline]] inline std::uint32_t ImageBase() {
    const std::uint32_t base = image::g_runBase;
    if (__builtin_expect(base == 0, 0)) image::ImageBaseUnset();
    return base;
}
#endif

// A VA in the image's data, as a place: a 32-bit value on every host, since
// the image lies below 16 MB (docs/x64-build-design.md 8.1). The memory
// accessors widen it (zero-extend) where they dereference.
[[gnu::always_inline]] inline std::uint32_t Img(std::uint32_t va) { return ImageBase() + (va - image::kBase); }

// A place in the image as its VA, for a message: the logs, symbols.toml and
// the tools speak VAs (docs/relocatable-image-design.md 8, 9). The place is
// 32 bits wide by the same rule; a native pointer that may lie anywhere is
// narrowed by Low32() below, a Fatal at or above 4 GB.
[[gnu::always_inline]] inline std::uint32_t VaOf(std::uint32_t place) { return place - ImageBase() + image::kBase; }

// hook/log.h's Fatal, declared here so this header stays free of Windows (the
// generated symbol header and the launcher include it). Only Low32 and
// LowBlock name it, and only on the 64-bit build.
[[noreturn]] void Fatal(const char* fmt, ...) __attribute__((format(printf, 1, 2)));

// A native address as the 32-bit word the game's memory holds (docs/x64-
// build-design.md 2 and 8.1): on the 32-bit build the cast; on the 64-bit
// build a Fatal when the address lies at or above 4 GB - the loud trap for an
// address the low-memory design missed, named by the caller's file, line and
// function. The 64-bit process keeps everything the game can see below 4 GB by
// placement (a fixed-base executable: the main stack, the heap, every
// VirtualAlloc(nullptr), our DLL at 0x10000000), so a value that trips this is
// a defect of the design to be named, not a number to truncate.
//
// Two spellings, not one function with defaulted arguments: a
// __builtin_FUNCTION() default puts the caller's name in .rdata even where
// the branch that reads it is compiled out, and on i686 even an always-inline
// function of the cast moves blocks (host.cpp DetectHost: measured 7
// disassembly lines against the cast's 0), while the 32-bit build must stay
// byte for byte what it was (tools/codegen_same.py, which compares code and
// .rdata; the coordinator's call, 2026-11-01). So on i686 Low32 is the cast
// itself, a macro: write it unqualified, Low32(p), never ::bof3::Low32(p) and
// never as a function's address; p is evaluated once.
//
// On x86-64 it is a template over the pointer's type, not a function of
// const void*: what the game's words hold includes our functions (a handler
// table's cell, a stand-in a patch stores: `Low32(&OpenStandIn0)`), which
// never convert to a data pointer, and the volatile objects the helpers take
// (`Addr(const volatile void*)`). Anything that is not a pointer is refused
// at compile time: a word, a Va or a Slot32 is not an address to narrow.
//
// The based build (docs/based-image-design.md 3.2): null gives 0; any other
// address must lie in the window, whose low 32 bits are then its word; and a
// function pointer is refused at compile time (the owner, 2026-12-01, item
// 12a): our functions lie outside the window, so a function of ours becomes a
// word only as OwnCode(&f) (common/code_word.h), and every site still
// narrowing one is found by the compiler, not by a run.
#if defined(BOF3X_BASED)
namespace image {
// The window's native base: 4 GB on a 4 GB boundary, reserved by the
// start-up before any initialiser (docs/based-image-design.md 2.1, 2.3), set
// once there and never changed; 0 before. Defined by the system's start-up
// (POSIX: hook/exe_host_posix.cpp's .preinit_array entry). The asm reads it
// as Bof3_Window (game/task_switch_x86_64.h: sp = window + word).
extern std::uintptr_t g_window BOF3_ASM_NAME(Bof3_Window);
// The image's place for the asm that addresses it with a VA as the
// displacement (design 2.1, 6): g_window + ImageBase() - 0x400000, what
// Bof3_ImageMove is to the narrow builds' asm. Set with g_window; the asm
// reads it as Bof3_ImageAt.
extern std::uintptr_t g_imageAt BOF3_ASM_NAME(Bof3_ImageAt);
}  // namespace image
template <class P>
[[gnu::always_inline]] inline std::uint32_t Low32(P p, const char* file = __builtin_FILE(), unsigned line = __builtin_LINE(),
                                                  const char* function = __builtin_FUNCTION()) {
    static_assert(std::is_pointer_v<P>, "Low32 narrows a pointer (an object's address), nothing else");
    static_assert(!std::is_function_v<std::remove_pointer_t<P>>,
                  "Low32 of a function pointer: in the based build a function of ours becomes a word only as "
                  "OwnCode(&f) (docs/based-image-design.md 10, item 12a)");
    if (!p) return 0;
    const auto v = reinterpret_cast<std::uintptr_t>(p);
    if ((v >> 32) != (image::g_window >> 32))
        Fatal("%s:%u %s: %p lies outside the window 0x%llX..0x%llX, where no word of the game can name it "
              "(docs/based-image-design.md 3.2)",
              file, line, function, reinterpret_cast<const void*>(v),
              static_cast<unsigned long long>(image::g_window),
              static_cast<unsigned long long>(image::g_window) + 0x100000000ull);
    return static_cast<std::uint32_t>(v);
}
#elif UINTPTR_MAX > 0xFFFFFFFFu
template <class P>
[[gnu::always_inline]] inline std::uint32_t Low32(P p, const char* file = __builtin_FILE(), unsigned line = __builtin_LINE(),
                                                  const char* function = __builtin_FUNCTION()) {
    static_assert(std::is_pointer_v<P>, "Low32 narrows a pointer (an object's or a function's address), nothing else");
    const auto v = reinterpret_cast<std::uintptr_t>(p);
    if (v > 0xFFFFFFFFu)
        Fatal("%s:%u %s: %p lies above 4 GB, where no word of the game can hold it (docs/x64-build-design.md 2)", file,
              line, function, reinterpret_cast<const void*>(v));
    return static_cast<std::uint32_t>(v);
}
#else
#define Low32(p) (static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p)))
#endif
}  // namespace bof3

// The function's name at global scope on x86-64, as the macro's is on i686:
// the sites write Low32(p) unqualified from every namespace (the game files,
// the hook files, the render shim), and the two builds must read one
// spelling (measured: 4,755 "use of undeclared identifier 'Low32'" in 311
// objects of the first x86_64 compile of the narrowed tree, 2026-11-01).
#if UINTPTR_MAX > 0xFFFFFFFFu
using ::bof3::Low32;
#endif

namespace bof3 {

// A heap block a word of the game may hold (docs/x64-build-design.md 5: the
// chokepoint, Crt_malloc and Crt_calloc in crt_rest.cpp): the block itself,
// checked as Low32 checks; the message names the size. Null passes - a
// refused allocation is the caller's to see, as today.
//
// The based build: the block must lie in the window (the arena is always on
// there and lies inside it: docs/based-image-design.md 5.3).
#if defined(BOF3X_BASED)
[[gnu::always_inline]] inline void* LowBlock(void* p, unsigned bytes, const char* function = __builtin_FUNCTION()) {
    if (p && (reinterpret_cast<std::uintptr_t>(p) >> 32) != (image::g_window >> 32))
        Fatal("%s: a heap block of %u bytes at %p lies outside the window 0x%llX, where no word of the game can "
              "name it (docs/based-image-design.md 5.3: the arena lies inside the window)",
              function, bytes, p, static_cast<unsigned long long>(image::g_window));
    return p;
}
#elif UINTPTR_MAX > 0xFFFFFFFFu
[[gnu::always_inline]] inline void* LowBlock(void* p, unsigned bytes, const char* function = __builtin_FUNCTION()) {
    if (reinterpret_cast<std::uintptr_t>(p) > 0xFFFFFFFFu)
        Fatal("%s: a heap block of %u bytes at %p lies above 4 GB, where no word of the game can hold it "
              "(docs/x64-build-design.md 5: the heap lies below 4 GB by the fixed-base executable's placement)",
              function, bytes, p);
    return p;
}
#else
[[gnu::always_inline]] inline void* LowBlock(void* p, unsigned) { return p; }
#endif

// --- A word as a place: Wide (docs/based-image-design.md 3, 3.1) -------------
//
// The one door from a 32-bit word of the game - an image address, a pool
// packet, a heap block, a stack slot - to a native pointer of type T. Stage B
// writes every data-side widening through it (WD1..WD10); a code word goes
// through CodeFn or CodeTarget (common/code_word.h), never this, since
// window + token is the closed token range.
//
//   32-bit:        a macro, the exact tokens of today's widening, so the
//                  machine code cannot move (tools/codegen_same.py), as
//                  Low32's macro (above).
//   narrow 64-bit: the same zero-extension (a signed word converts as
//                  static_cast<std::uintptr_t> converts it today), through a
//                  template that refuses a function type.
//   based:         a null word gives a null pointer, so the game's null tests
//                  after a widening still hold (3.1); any other word is
//                  window + word. A function type is refused here too.
//
// Write it unqualified, Wide(T, w), as Low32. T is a pointer type with no
// comma outside parentheses (a macro argument: name a template type by an
// alias first); w is evaluated once.
#if UINTPTR_MAX > 0xFFFFFFFFu
template <class T, class W>
[[gnu::always_inline]] inline T WidenWord(W w) {
    static_assert(std::is_pointer_v<T>, "Wide gives a pointer type");
    static_assert(!std::is_function_v<std::remove_pointer_t<T>>,
                  "Wide of a function type: a code word becomes a function through CodeFn(T, w) "
                  "(docs/based-image-design.md 3.1, 9.1)");
    static_assert(std::is_integral_v<W> || std::is_enum_v<W>, "Wide widens a word, nothing else");
#if defined(BOF3X_BASED)
    const auto word = static_cast<std::uint32_t>(w);
    return word ? reinterpret_cast<T>(image::g_window + word) : nullptr;
#else
    return reinterpret_cast<T>(static_cast<std::uintptr_t>(w));
#endif
}
#define Wide(T, w) (::bof3::WidenWord<T>(w))
#else
#define Wide(T, w) (reinterpret_cast<T>(static_cast<std::uintptr_t>(w)))
#endif

// --- A word handed to a method of ours as an argument -----------------------
//
// The game's COM calls (d3d.cpp's call types and its two Com helpers) pass
// their arguments as 32-bit words, and the methods of ours they reach (the
// render shim's) take pointers. On the 32-bit and the narrow 64-bit builds a
// word is the address itself: WordArg is the word. In the based build it is a
// pointer-wide argument: a word goes as Wide makes it (window + word, null for
// 0), so a pointer parameter receives the place and a 32-bit parameter (a
// count, flags, a colour) reads the word back as the low half; a pointer of
// ours (a local, a rect) goes as it is. A 32-bit argument alone would leave the
// register's high half undefined (a null word came with 0x00007FFF above it),
// and the callee cannot tell a word from a pointer of ours outside the window:
// the snapshot's own stack, where a restore rebuilt the glyph textures
// (WC4-r, 2026-12-03).
#if defined(BOF3X_BASED)
struct WordArg {
    std::uintptr_t v;
    WordArg(std::uint32_t w) : v(reinterpret_cast<std::uintptr_t>(Wide(void*, w))) {}
    template <class T> WordArg(T* p) : v(reinterpret_cast<std::uintptr_t>(p)) {}
};
static_assert(sizeof(WordArg) == sizeof(void*) && std::is_trivially_copyable_v<WordArg>,
              "WordArg goes in a register, as a pointer argument does");
#else
using WordArg = std::uint32_t;
#endif

// --- A named place of the image, for the generated header -------------------
//
// tools/gen_symbols.py's named-data macros (Cond_Flags, BOF3_GAME, every
// typed entry of symbols.toml) place a VA through Img and cast the place to
// the entry's pointer type: reinterpret_cast<T *>(BOF3_IMG_AT(Img(va))). The
// place is an image word, never 0.
//
//   32-bit, narrow 64-bit: the word itself, so the macros are today's tokens
//                  (a pair of parentheses more) and the code cannot move.
//   based:         window + word: the image lies in the window, and the bare
//                  word, an address below 4 GB, is nothing of the process's
//                  (the based Windows exe's first start stopped on it: a
//                  Low32 of Cond_Flags, field_7.cpp).
#if defined(BOF3X_BASED)
#define BOF3_IMG_AT(w) (::bof3::image::g_window + static_cast<std::uint32_t>(w))
#else
#define BOF3_IMG_AT(w) (w)
#endif

// --- A value carried in a pointer (docs/based-image-design.md 9.3) ----------
//
// A cast whose pointer carries a plain value and names no place in the game's
// memory - an SDL window id, a GetProcAddress ordinal, an ImGui id, a
// sentinel, a crash test's deliberate fault address, a number passed in a
// pointer-typed argument - wrapped so that tools/width_census.py classes it
// `value_in_pointer` by its spelling, not by a list of lines. The argument
// itself on every build.
#define BOF3_VALUE_IN_POINTER(expr) (expr)

// --- An object of ours a word names (docs/based-image-design.md 5.1, 5.2) ----
//
// A static of ours whose address the game's words hold - a COM singleton the
// game calls through, a room the game reads text from - must lie in the
// window in the based build, where our own data section does not. One macro
// declares each:
//
//   BOF3_IN_WINDOW(Device, g_device, {g_device_vtable, 0, false, 0});
//   static BOF3_IN_WINDOW(Message[8], g_messages);
//
// The third argument, if any, is a braced initialiser; an array is written
// as its type, T[N]. `static` is written in front of the macro as in front of
// the declaration; an alignment is not (the based form is a reference, which
// takes none): BOF3_IN_WINDOW_ALIGNED(A, T, name, ...) gives the object
// alignas(A), with or without `static` in front. On the 32-bit and narrow
// builds its alignas follows the name (`T name alignas(A)`, which appertains
// to the object as a leading alignas does), since `static alignas(A) T name`
// does not compile.
//
//   32-bit and narrow 64-bit: the declaration as written (T name = init;),
//                  so the code is unchanged by construction.
//   based:         a reference, bound in a dynamic initialiser to a block of
//                  the room of ours (a bump allocator inside the window,
//                  design 2.2, 5.1), the object constructed there from the
//                  same initialiser (value-initialised without one, as a
//                  static is zero-initialised). Uses keep their spelling.
//
// BOF3_IN_WINDOW_EXTERN(T, name) declares one in another file.
#if defined(BOF3X_BASED)
namespace window {
// The room of ours, as words of the window (design 2.2): 16 MB above the
// 24-bit reach, committed as blocks are taken.
inline constexpr std::uint32_t kRoomLo = 0x01000000;
inline constexpr std::uint32_t kRoomHi = 0x02000000;
// A block of the room of ours: `bytes` at `align` (a power of two), inside the
// window, never freed; ready before any initialiser (design 2.3 step 1): a
// bump allocator whose cursor is constant-initialised (common/window_room.cpp).
// A room that cannot hold the block, or a commit the system refuses, is a
// Fatal naming the block. `name`, `file` and `line` are the declaration's, for
// the block's log line (RoomLog).
void* RoomTake(std::size_t bytes, std::size_t align, const char* name, const char* file, unsigned line);
// The bytes taken so far, from kRoomLo (for a message).
std::size_t RoomUsed();
// The bytes committed so far, from kRoomLo: every 64 KB grain up to the end of
// the last block taken, and nothing past it. A word of the room at or past
// kRoomLo + RoomCommitted() names an uncommitted page.
std::size_t RoomCommitted();
// One log line a block, `room        <name> 0x0XXXXXXX <bytes> (<file>:<line>)`
// (docs/state-hash.md 9.5: the place of each object of ours a word names, for
// the based run's comparison with the narrow one): the blocks taken so far -
// at start-up, before the log was open - and from then on each block as it is
// taken. Called once, by the start-up, once the log is open
// (span_words::BeforeInjects).
void RoomLog();
// The object and its initialiser in one aggregate, so an array is
// constructed in place as a scalar is (an array placement new is not).
template <class T, std::size_t A = alignof(T)>
struct alignas(A) Box {
    T v;
};
}  // namespace window
#define BOF3_IN_WINDOW_BOX(A, T, name, ...)                                                                           \
    std::type_identity_t<T>& name = (::new (::bof3::window::RoomTake(sizeof(::bof3::window::Box<T, A>), A, #name,  \
                                                                     __FILE__, __LINE__))                             \
                                         ::bof3::window::Box<T, A>{__VA_ARGS__})                                      \
                                        ->v
#define BOF3_IN_WINDOW(T, name, ...) BOF3_IN_WINDOW_BOX(alignof(T), T, name __VA_OPT__(, ) __VA_ARGS__)
#define BOF3_IN_WINDOW_ALIGNED(A, T, name, ...) BOF3_IN_WINDOW_BOX(A, T, name __VA_OPT__(, ) __VA_ARGS__)
#define BOF3_IN_WINDOW_EXTERN(T, name) extern std::type_identity_t<T>& name
#else
#define BOF3_IN_WINDOW(T, name, ...) std::type_identity_t<T> name __VA_OPT__(= __VA_ARGS__)
#define BOF3_IN_WINDOW_ALIGNED(A, T, name, ...) std::type_identity_t<T> name alignas(A) __VA_OPT__(= __VA_ARGS__)
#define BOF3_IN_WINDOW_EXTERN(T, name) extern std::type_identity_t<T> name
#endif

// --- A DirectInput object as a word (docs/based-image-design.md 5.4) ---------
//
// The game's slots DInput_Object, DInput_Keyboard and DInput_Joystick hold a
// DirectInput object of the system's (dinput.dll), which in the based build
// lies outside the window. There the word is a handle - index + 1 into a
// table of ours, so 0 stays null and a stray widening of one lands in the
// closed first range - and its readers look it up.
//
//   32-bit:        DInputWord(p) is Low32(p); DInputOf(T, w) the widening's
//                  tokens (macros, as Low32 and Wide).
//   narrow 64-bit: Low32's check and the zero-extension.
//   based:         the table's lookups, out of line, defined with the table
//                  g_dinput at the end of game/platform/d_input.cpp (stage
//                  B's handle unit, WB3b); the slots' stores and reads there
//                  spell them through d_input.cpp's DInputSet and DInputAs.
#if defined(BOF3X_BASED)
std::uint32_t DInputHandle(void* object);
void* DInputObject(std::uint32_t handle);
#define DInputWord(p) (::bof3::DInputHandle(p))
#define DInputOf(T, w) (static_cast<T>(::bof3::DInputObject(w)))
#else
#define DInputWord(p) Low32(p)
#define DInputOf(T, w) Wide(T, w)
#endif

// The linked range of Capcom's code, 0x401000..0x5C4000 (BOF3.exe's .text to
// .rdata; .stub's extent in bof3x.exe, exe_layout.h).
namespace image {
inline constexpr std::uint32_t kCodeLo = 0x401000;
inline constexpr std::uint32_t kCodeHi = 0x5C4000;
}  // namespace image

// A VA in the image's code, as a place to call or to store where the game
// calls (docs/relocatable-image-design.md 4.4, mode B). Hosted, the VA itself:
// BOF3.exe's code is mapped there, and Inject's jmp at the start of each
// function of ours. In bof3x.exe, which maps no code of Capcom's, the VA's
// place in the bind table: an entry of a table of jumps, one per VA, to the
// function of ours symbols.toml's `impl` names (src/hook/bind.cpp) - a value
// that names its VA wherever the game copies it; a VA it does not name - a function Capcom's alone,
// a cell that is not a function - gives the trap, Img(va) on the no-access
// stub page, where a call faults and the crash reporter names the VA and its
// function. A table holds such cells legitimately (the MP3 decoder's
// functions, d3d_list's software handlers: never called by default), so this
// spelling does not stop the game for a miss; the call spellings below do.
// Valid from before DllMain: the namespace-scope tables built from places
// call it in the DLL's CRT start-up. Out of line, in src/hook/bind.cpp (the
// launcher, which includes this header through the generated one, never
// places an address, so it never needs the definition).
std::uint32_t Code(std::uint32_t va);

// The same at a call, where a VA with no function of ours behind it is a
// Fatal naming the VA, before the call (design 4.4): the call-through
// helpers (the four harnesses' *_AT and *_WORD).
std::uint32_t CodeToCall(std::uint32_t va);

// Whether a word read from the game's memory is a code word - a handler a
// .data table holds, checked before it is called (the eight dispatchers that
// refuse an index past their table, field_e1.cpp CodeAt and its kind). Hosted:
// a VA in BOF3.exe's .text. In bof3x.exe: one of our functions the bind
// table names - a bound word; the trap (an unbound cell's Img(va)) and data
// are not.
bool IsCodeWord(std::uint32_t word);

// A code word known only at run time, as a place to call (design 4.4: the
// call-through helpers' fix point). Two kinds of word reach it, and in our
// source they look alike: a code VA (a cell of one of our own constant tables
// picked by an index, a helper's parameter, a ternary of two constants), and a
// word the game holds (a cell of a .data step table, an operand read from the
// code), which is already a place - hosted Capcom's VA, its own place; in
// bof3x.exe a function of ours, bound by the loader or stored by our code.
//
// Told apart by the value: a word in the linked code range
// image::kCodeLo..kCodeHi is a VA and becomes Code(va); any other word is a
// place and passes through - in bof3x.exe a bound word, one of our functions
// in the DLL. That holds while no place of ours lies in the linked code range:
// at base 0x400000 the range is the image's own stub page, where the only
// words the game holds are the trap's (an unbound cell's Img(va), which reads
// as its VA and gives the trap again); a moved image lies wholly off the
// linked span 0x400000..0x98F000 (host.cpp refuses any other base), the
// developer launcher and the loader fence the span's free parts (launcher.cpp
// FenceLinkedSpan, exe_host.cpp Fence), and a module found in the linked code
// range is a Fatal.
[[gnu::always_inline]] inline std::uint32_t CodePlace(std::uint32_t word) {
    return word - image::kCodeLo < image::kCodeHi - image::kCodeLo ? Code(word) : word;
}

// CodePlace at a call: a VA with no function of ours is a Fatal (CodeToCall).
[[gnu::always_inline]] inline std::uint32_t CodePlaceToCall(std::uint32_t word) {
    return word - image::kCodeLo < image::kCodeHi - image::kCodeLo ? CodeToCall(word) : word;
}

// --- A VA as a type, bof3::image::Va (design 2.2; RB0's prototype) ----------
//
// A VA held in an image::Va is a name the compiler keeps apart from a place: it adds
// an offset (a Va), two of them subtract to a distance (an integer), and it
// does not convert to an integer. So a memory accessor given a Va places it
// through its Va overload, and a site that would use a VA as a value - store
// it, compare it with a place, pass it as an integer - does not compile until
// someone decides what it means: Img(va) for a place, va.v for the name.
//
// It lives in bof3::image, not bof3: gapwatch.cpp, snapshot.cpp and
// gfx_snapshot.cpp each have a function bof3::(anonymous)::Va (a pointer as
// an integer), which a bof3::Va would make ambiguous.
namespace image {
struct Va {
    std::uint32_t v;
};
constexpr Va operator+(Va a, std::int32_t n) { return Va{a.v + static_cast<std::uint32_t>(n)}; }
constexpr Va operator+(Va a, std::uint32_t n) { return Va{a.v + n}; }
constexpr Va operator-(Va a, std::int32_t n) { return Va{a.v - static_cast<std::uint32_t>(n)}; }
constexpr Va operator-(Va a, std::uint32_t n) { return Va{a.v - n}; }
constexpr std::int32_t operator-(Va a, Va b) { return static_cast<std::int32_t>(a.v - b.v); }
constexpr bool operator==(Va a, Va b) { return a.v == b.v; }
}  // namespace image

// --- A code VA as a type, bof3::image::CodeVa (design 4.4) -------------------
//
// The same shape as Va, for an address in Capcom's code: a name that adds an
// offset, subtracts to a distance, and does not convert to an integer. It is a
// separate type so neither is passed where the other is meant: a Va handed to
// a code place, or a CodeVa to a data accessor, does not compile (stage C2's
// reviewer relies on that). There is no Code(CodeVa) and no Img(CodeVa): a
// code constant is placed as ::bof3::Code(kX.v) - consteval in stage B, the
// only spelling that left the machine code as it was (wave 1, RB2 and RB4
// finding 1), the bind table's lookup since stage C2 - and named as kX.v (a
// log line, an Inject argument, a VA a test compares).
namespace image {
struct CodeVa {
    std::uint32_t v;
};
constexpr CodeVa operator+(CodeVa a, std::int32_t n) { return CodeVa{a.v + static_cast<std::uint32_t>(n)}; }
constexpr CodeVa operator+(CodeVa a, std::uint32_t n) { return CodeVa{a.v + n}; }
constexpr CodeVa operator-(CodeVa a, std::int32_t n) { return CodeVa{a.v - static_cast<std::uint32_t>(n)}; }
constexpr CodeVa operator-(CodeVa a, std::uint32_t n) { return CodeVa{a.v - n}; }
constexpr std::int32_t operator-(CodeVa a, CodeVa b) { return static_cast<std::int32_t>(a.v - b.v); }
constexpr bool operator==(CodeVa a, CodeVa b) { return a.v == b.v; }
}  // namespace image

// A Va as a place: a Va may be computed at run time (a table's VA plus a
// scaled index).
[[gnu::always_inline]] inline std::uint32_t Img(image::Va va) { return Img(va.v); }

}  // namespace bof3

// The code words' helpers (CodeFn, CodeTarget, OwnCode, CodeSlot32), so that
// every file that places an address has both doors.
#include "common/code_word.h"
