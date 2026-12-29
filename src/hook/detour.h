// The detour layer: redirect one original function to one of ours.
//
// Scaffolding, built to be dismantled (docs/PLAN.md section 2). It is a
// five-byte near jmp and nothing else - no trampoline, no disassembler -
// which is sound only because of two commitments made elsewhere:
//
//   * BOF3.exe is /FIXED at 0x400000 with no .reloc, so a literal address is
//     the function, every run (docs/PLAN.md section 1).
//   * A replaced function is replaced WHOLE. We never resume into the original
//     body, so the prologue bytes the jmp destroys never execute again
//     (CLAUDE.md rule 4 - no stubs, and no wrappers either).
//
// Technique as described in docs/prior-art/tr1x.md section 2.1; implemented
// from that description, not from their source.
#pragma once

#include <cstdint>

#include "common/image_base.h"  // Low32: the PatchBytes wrapper

namespace bof3 {

// Refuses to continue unless the main module is the exact BOF3.exe that
// symbols.toml describes. Call once, before any Inject - in the hosted build
// (host.h); the exe host checks its own layout instead (exe_host.cpp).
void VerifyImage();

// enabled:  original -> ours. Every caller in the game reaches our function.
// disabled: ours -> original. Every caller, including our own code, reaches
//           Capcom's function - original behaviour, same process, same loader.
//
// A function is disabled by listing its name in the BOF3X_ORIGINAL environment
// variable (comma or space separated), or all of them with BOF3X_ORIGINAL=*;
// `-NAME` takes one back out of `*` (NameListed in detour.cpp). Disabling
// writes the jmp over the start of OUR function, not Capcom's.
//
// `instrument`: a probe that wraps Capcom's function and changes nothing it
// does (the Rand counter) is not game code, and neither the name nor `*`
// switches it off - as RetargetCall's flag below.
//
// BOF3X_OFF (the player's switch, below PatchBytes) does not reach a detour:
// a non-instrument detour whose name stands in it, bare or as `-NAME`, is a
// Fatal that points at the hosted build's BOF3X_ORIGINAL.
//
// In bof3x.exe (the exe host) nothing is written: no code of Capcom's is
// mapped, and every place of `original` is already `ours` - the bind table's
// function for that VA (bind.h; docs/relocatable-image-design.md 4.1). The
// pair is checked against the table, a difference a Fatal, and recorded.
void Inject(const char* name, std::uint32_t original, void* ours, bool instrument = false);

// Re-aims ONE relative call inside an original function at ours, leaving the
// callee and its other callers alone: for a divergence that belongs to one
// call site of a function with many. Refuses unless `site` holds a CALL to
// `expected`. BOF3X_ORIGINAL=<name> leaves the site untouched - unless
// `instrument`: a probe that replaces nothing of Capcom's (the input recipe
// and recorder) is not game code, and `*` must not switch it off
// (docs/input-script.md section 5a). True when the call was re-aimed (false
// under BOF3X_ORIGINAL): the divergence keeps which draw the site calls as a
// value of its own from this. In the exe host nothing is written - there is no
// code at `site` - and the answer is the same (docs/operand-store.md).
bool RetargetCall(const char* name, std::uint32_t site, std::uint32_t expected, void* ours,
                  bool instrument = false);

// Replaces `count` bytes of original code or data in place: for a divergence
// that is an operand - a constant the original pushes - and nothing else.
// Refuses unless the bytes there are `expected`. BOF3X_ORIGINAL=<name> leaves
// them alone. True when the bytes went in (false under BOF3X_ORIGINAL): the
// divergence keeps the value it wrote as its own from this, and our readers
// read that, never the code. In the exe host an operand inside Capcom's code
// range is not written at all (docs/operand-store.md, code_bytes.h's hosted
// check); outside it the write is the same in both hosts.
bool PatchBytes(const char* name, std::uint32_t at, const std::uint8_t* expected,
                const std::uint8_t* replacement, std::uint32_t count);

// The same for a switch of ours - a byte of our module that our code reads,
// given as its native address (docs/based-image-design.md 5.5): the 97 sites
// that spell `PatchBytes(name, Low32(&g_switch), ...)` today drop the Low32
// in stage B. On the 32-bit and narrow 64-bit builds an always-inline wrapper
// over the word form, so each call is the call it is today
// (tools/codegen_same.py). In the based build our module lies outside the
// window, where Low32 is a Fatal, and the overload has its own body, with no
// linked-span test (a switch of ours is never code), written in detour.cpp
// by stage B's start-up units; until then nothing defines it, and the based
// preset compiles and does not link.
#if defined(BOF3X_BASED)
bool PatchBytes(const char* name, const volatile void* ours, const std::uint8_t* expected,
                const std::uint8_t* replacement, std::uint32_t count);
#else
[[gnu::always_inline]] inline bool PatchBytes(const char* name, const volatile void* ours,
                                              const std::uint8_t* expected, const std::uint8_t* replacement,
                                              std::uint32_t count) {
    return PatchBytes(name, Low32(ours), expected, replacement, count);
}
#endif

// BOF3X_OFF, the player's switch (docs/launcher-settings.md, "off="; the ini
// key off= sends it): the names of PatchBytes and RetargetCall - the code
// names, whose original behaviour our code holds already - in BOF3X_ORIGINAL's
// list syntax (`*` for every code name, `-NAME` to take one back out). Both
// hosts read it. A code name in either variable is off; the OFF log line says
// which variable turned it off, and BOF3X_ORIGINAL's hosted A/B meaning is
// unchanged. A RetargetCall with `instrument` ignores it, as it ignores
// BOF3X_ORIGINAL. InjectReport refuses a name in BOF3X_OFF that is not a code
// name (src/common/code_names.h, generated by tools/ledger_switches.py; CLAUDE.md
// rule 4) and logs a code name that this start did not ask for as not active.

// A runnable byte-copy of an original function, for shadow-checking our
// replacement against it in the same process (BOF3X_SHADOW). Not a trampoline:
// nothing resumes into the original body. Sound only for a function whose
// every relative transfer stays inside [original, original + size) - calls
// through absolute or register addresses are fine - which the caller must
// have established from the disassembly. Call BEFORE Inject, which destroys
// the first five bytes. The copy lives in process memory only.
//
// A relative CALL - or a tail JMP - that does leave the range is named in
// `calls`: the offset of its E8 or E9 byte, and where the copy should call
// instead - null for "where the original called", or another clone, so that a
// cloned caller reaches the cloned callee and never ours. An entry that is itself a CALL or JMP (E8 or
// E9 at offset 0) is refused as a patch unless `calls` names offset 0; an
// int3 (CC) at the entry is always refused.
//
// `expected` is what the original calls there - the callee's address in the
// image - when the caller knows it: the copy is refused if the site reaches
// anything else, which is how a site the tracer or a RetargetCall has already
// re-aimed is caught instead of copied. 0 leaves it unchecked; a null target
// is then still refused if the site leaves the image. A null target that
// lands on an entry Inject has patched is logged, not refused: that callee is
// an earlier module's, checked against its own copy, and runs on both sides.
struct CloneCall {
    std::uint32_t offset;
    const void* target;
    std::uint32_t expected = 0;
};
void* CloneOriginal(const char* name, std::uint32_t original, std::uint32_t size,
                    const CloneCall* calls = nullptr, int n_calls = 0);

// True if `name` is listed in the BOF3X_SHADOW environment variable (the same
// list syntax as BOF3X_ORIGINAL).
//
// Only i386 has a shadow fuzz: Capcom's code is 32-bit x86 and runs in no other
// build's process, the 64-bit exe host refuses BOF3X_SHADOW (exe_host.cpp), and
// the fuzz files that define every module's SelfTest() are not in the 64-bit
// source list (CMakeLists.txt, docs/x64-build-round.md 2). So on every other
// target (x86-64; ARM64 since docs/x87-control-word.md 7, call 2) the answer is
// a constant false, which lets the compiler drop each `if (bof3::WantsShadow("m"))
// m::SelfTest();` site with its reference to the absent SelfTest - the link
// resolves by that folding (measured 2026-11-01: 251 undefined SelfTests with
// the function out of line). The presets build RelWithDebInfo; an unoptimised
// build of another target needs the sites under a preprocessor test instead.
#if !defined(__i386__)
[[gnu::always_inline]] constexpr inline bool WantsShadow(const char*) noexcept { return false; }
#else
bool WantsShadow(const char* name);
#endif

// True if this original address has been passed to Inject - in either
// direction, so the answer is the same with and without BOF3X_ORIGINAL. For
// tooling that must treat "a function we own" alike in both configurations.
bool IsOwned(std::uint32_t original);

// True if this original address was passed to Inject and the detour is ON -
// false for one BOF3X_ORIGINAL left as Capcom's code. For the call trace's
// BOF3X_CALLTRACE_REACH, which arms those.
bool IsEnabled(std::uint32_t original);

// Null, or the variable that turns the code name off in this start
// ("BOF3X_ORIGINAL" or "BOF3X_OFF"): for a switch of ours that changes during
// play and so cannot ask through PatchBytes (DIV-0258's steal rolls).
const char* CodeNameOff(const char* name);

// Every address passed to Inject, in order: [0, OwnedCount()). For the exe
// host's check that .stub holds nothing but the jmps (exe_host.cpp), and
// code_bytes.cpp's UnderJmp overlap test.
int OwnedCount();
std::uint32_t OwnedAddress(int i);
bool OwnedEnabled(int i);

// Summary lines for the log once every module has registered; then the check
// of BOF3X_OFF's names: a Fatal on one that is not a code name, a log line
// for a code name this start did not ask for.
void InjectReport();

}  // namespace bof3

// `name` is bound in bof3/symbols.gen.h: bof3::addr::name is the address,
// ::name is our function. Keep each line next to the code it installs, so an
// address and its implementation are reviewed in one diff (CLAUDE.md rule 3).
#define BOF3_INJECT(name) \
    ::bof3::Inject(#name, ::bof3::addr::name, reinterpret_cast<void*>(&::name))
