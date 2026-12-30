// The aarch64 text of the register entries that must stay asm on ARM64
// (docs/arm64-linux-round.md 1.3, row 4; wave A1, unit A1-e): the three
// jumps through SoundRest_g (core/sound.cpp), the tail jump through a
// chapter's call table (Scenario_CallA, Scenario_CallB in
// field/field_6.cpp) and Cfg_Load's frame (platform/magic_080.cpp). Each
// is the template of a naked function's `#elif defined(__aarch64__)` arm, so
// that tools/probes/register_entry_probe.cpp runs the same text on the Pi
// with stand-ins for the game's symbols. The other register entries of
// row 4 are plain C++ on aarch64 (in their files).
//
// One calling rule on ARM64 (`__cdecl` is empty; cmake/linux_target.cmake).
// The AAPCS64 facts these use - "Procedure Call Standard for the Arm 64-bit
// Architecture", its sections "General-purpose Registers", "SIMD and
// Floating-Point Registers", "The Stack" and "Parameter Passing"; read from
// memory, not from the document, 2026-12-06:
//   x0..x7    arguments and results; x8 the indirect result location (a
//             caller's pointer for a returned struct): all caller-saved
//   x9..x15   temporaries, caller-saved
//   x16, x17  IP0 and IP1, temporaries a linker's veneer may also write
//   x18       the platform register (a temporary on Linux)
//   x19..x28  callee-saved; x29 the frame pointer, x30 the link register
//   v0..v7    floating-point and vector arguments and results
//   v8..v15   callee-saved in their low 64 bits only; v16..v31 temporaries
//   sp        16-aligned at every public interface (and at each access
//             through sp, when the system enables the check, as Linux does)
//   past eight of a kind, arguments are on the stack from sp at the entry
// So an entry that forwards "every argument where it lies" keeps x0..x8 and
// q0..q7 and sp, and may write x9..x17 freely.
//
// Symbols: the small code model (adrp and the page offset), with the
// definitions in the same linked image, as the x86-64 arms' RIP-relative
// loads assume. The spelling is common/asm_name.h's BOF3_PAGE and
// BOF3_PAGEOFF: `:lo12:` on ELF, where BOF3_SYM's prefix is empty, and
// @PAGE / @PAGEOFF on Mach-O, where it is `_` (docs/macos-round.md 1.3, seam
// 10). Apple's calling rule (seam 11) packs stack arguments by their size
// and passes every variadic one on the stack; these entries forward the
// stack untouched and none reads an argument from it, so it holds for them
// (wave M0, M0-c).
#pragma once

#if defined(__aarch64__)

#include "common/asm_name.h"

// A jump through a table of 8-byte code pointers, `table` a symbol and the
// entry's byte offset the asm's operand %c0 (an "i" operand): the caller's
// x0..x8, q0..q7 and stack reach the target as they were, and the return is
// the target's, to the caller. x16 (IP0) is the scratch. The x86-64 arm's
// `jmp *off+table(%rip)`.
#define BOF3_A64_TABLE_JUMP(table)                                                                             \
    "adrp x16, " BOF3_PAGE(table) "\n\t"                                                                        \
    "add x16, x16, " BOF3_PAGEOFF(table) "\n\t"                                                                 \
    "ldr x16, [x16, #%c0]\n\t"                                                                                  \
    "br x16"

// Scenario_CallA / Scenario_CallB in the based build (field/field_6.cpp;
// docs/based-image-design.md 6, docs/based-image-code-words.md 2.2): the x86-64
// arm's steps on aarch64. Operands: %c0 and %c1 the low and high halves of
// the chapter byte's VA (Scenario_Chapter), %c2 and %c3 those of the chapter
// table's VA; both VAs are displacements from the image's place
// (Bof3_ImageAt), as in the other arms. The entry sees w0 = n & 0xFF, as
// the i686 entry sees ecx and the x86-64 one ecx; the chapter is
// sign-extended to 64 bits (a negative one reads below the table, as the
// i686 wrap does); the table word is a 32-bit place in the window; the
// entry's code word is looked up (Scenario_CodeLookup; a miss is its Fatal,
// before any jump) with every argument register kept: x0..x8 and q0..q7 in
// a 0xE0-byte frame under the saved fp and lr, so sp stays 16-aligned and
// the stack arguments are where the caller put them when the jump is made.
// x9..x12 and x16 are the scratch.
#define BOF3_A64_SCENARIO_CALL                                                                                 \
    "adrp x10, " BOF3_PAGE(Bof3_ImageAt) "\n\t"                                                                 \
    "ldr x10, [x10, " BOF3_PAGEOFF(Bof3_ImageAt) "]\n\t"                                                        \
    "movz x11, #%c0\n\t"                                                                                        \
    "movk x11, #%c1, lsl #16\n\t"                                                                               \
    "ldrsb x9, [x10, x11]\n\t"               /* Scenario_Chapter, the chapter, sign-extended */                   \
    "and w0, w0, #0xFF\n\t"                  /* n & 0xFF, the upper half of x0 cleared */                      \
    "movz x11, #%c2\n\t"                                                                                        \
    "movk x11, #%c3, lsl #16\n\t"                                                                               \
    "add x11, x10, x11\n\t"                                                                                     \
    "ldr w10, [x11, x9, lsl #2]\n\t"         /* the chapter's table, a 32-bit place */                        \
    "adrp x12, " BOF3_PAGE(Bof3_Window) "\n\t"                                                                  \
    "ldr x12, [x12, " BOF3_PAGEOFF(Bof3_Window) "]\n\t"                                                         \
    "add x10, x10, x12\n\t"                  /* window + word */                                             \
    "ldr w9, [x10, x0, lsl #2]\n\t"          /* the entry's code word */                                      \
    "stp x29, x30, [sp, #-0xE0]!\n\t"                                                                           \
    "mov x29, sp\n\t"                                                                                           \
    "stp x0, x1, [sp, #0x10]\n\t"                                                                               \
    "stp x2, x3, [sp, #0x20]\n\t"                                                                               \
    "stp x4, x5, [sp, #0x30]\n\t"                                                                               \
    "stp x6, x7, [sp, #0x40]\n\t"                                                                               \
    "str x8, [sp, #0x50]\n\t"                                                                                   \
    "stp q0, q1, [sp, #0x60]\n\t"                                                                               \
    "stp q2, q3, [sp, #0x80]\n\t"                                                                               \
    "stp q4, q5, [sp, #0xA0]\n\t"                                                                               \
    "stp q6, q7, [sp, #0xC0]\n\t"                                                                               \
    "mov w0, w9\n\t"                                                                                            \
    "bl " BOF3_SYM(Scenario_CodeLookup) "\n\t"                                                                  \
    "mov x16, x0\n\t"                                                                                           \
    "ldp q6, q7, [sp, #0xC0]\n\t"                                                                               \
    "ldp q4, q5, [sp, #0xA0]\n\t"                                                                               \
    "ldp q2, q3, [sp, #0x80]\n\t"                                                                               \
    "ldp q0, q1, [sp, #0x60]\n\t"                                                                               \
    "ldr x8, [sp, #0x50]\n\t"                                                                                   \
    "ldp x6, x7, [sp, #0x40]\n\t"                                                                               \
    "ldp x4, x5, [sp, #0x30]\n\t"                                                                               \
    "ldp x2, x3, [sp, #0x20]\n\t"                                                                               \
    "ldp x0, x1, [sp, #0x10]\n\t"                                                                               \
    "ldp x29, x30, [sp], #0xE0\n\t"                                                                             \
    "br x16"

// Cfg_Load's frame (platform/magic_080.cpp): the original's 0x3C bytes laid
// out at sp, `body` called with x0 = the frame. The x86-64 arm's shape: the
// frame's bytes, 4 of pad, then the frame record - the saved fp at frame +
// 0x40 and the return address (lr) at frame + 0x48, where the x86-64 arm has
// its return address - then the caller's frame from frame + 0x50. So what a
// copy from the frame runs past is this frame's pad, the return address and
// the caller's, as on x86, and a write over frame + 0x48 is the return.
#define BOF3_A64_CFG_FRAME(body)                                                                               \
    "sub sp, sp, #0x50\n\t"                                                                                     \
    "stp x29, x30, [sp, #0x40]\n\t"                                                                             \
    "add x29, sp, #0x40\n\t"                                                                                    \
    "mov x0, sp\n\t"                                                                                            \
    "bl " BOF3_SYM(body) "\n\t"                                                                                 \
    "ldp x29, x30, [sp, #0x40]\n\t"                                                                             \
    "add sp, sp, #0x50\n\t"                                                                                     \
    "ret"

#endif  // __aarch64__
