// A C symbol as the assembler spells it, for the hand-written asm and the
// asm-name aliases (docs/x64-asm-policy.md 4.4): the i686 ABI prefixes every
// C symbol with an underscore, the x86-64 ABI prefixes nothing, and
// __USER_LABEL_PREFIX__ is the compiler's word for which ("_" or empty), so
// one spelling serves both widths and a third would need nothing here.
//
//   BOF3_SYM(name)       the spelling inside an asm template:
//                          asm("jmp " BOF3_SYM(FieldMisc_TestFB));
//   BOF3_ASM_NAME(name)  the asm label of a declaration, the definition under
//                        a name the generated header declares with another
//                        signature:
//                          extern "C" int __cdecl Music_PlayEax(unsigned, int) BOF3_ASM_NAME(Music_Play);
//
// Header-only, free of Windows and of every other header of ours.
#pragma once

#define BOF3_ASM_STR2(x) #x
#define BOF3_ASM_STR(x) BOF3_ASM_STR2(x)
#define BOF3_SYM(name) BOF3_ASM_STR(__USER_LABEL_PREFIX__) #name
#define BOF3_ASM_NAME(name) __asm__(BOF3_SYM(name))

// The object format's spellings, for the hand-written asm of the ELF builds
// and of the Mach-O one (docs/macos-round.md 1.3, seam 10). The ELF text is
// the text these blocks had before the Mac, so no ELF object moves. COFF
// (the Windows builds) has no use for them, and they are not defined there:
// a use there does not compile.
//
//   BOF3_PAGE(name), BOF3_PAGEOFF(name)  a symbol's 4 KB page and its offset
//       in that page, the two halves of an ARM64 adrp pair:
//         "adrp x9, " BOF3_PAGE(Bof3_ImageAt) "\n\t"
//         "ldr x9, [x9, " BOF3_PAGEOFF(Bof3_ImageAt) "]\n\t"
//       ELF: `sym` and `:lo12:sym`; Mach-O: `_sym@PAGE` and `_sym@PAGEOFF`
//       (`:lo12:` fails there, "ADR/ADRP relocations must be GOT relative":
//       measured in wave M0, M0-c). The symbol is defined in the same linked
//       image as the asm, as every use here assumes (no GOT).
//   BOF3_LOCAL(label)  a label the assembler keeps to itself: `.Llabel` on
//       ELF, `Llabel` on Mach-O. On Mach-O `.Llabel` is an ordinary local
//       symbol, and under .subsections_via_symbols (clang emits it in every
//       Mach-O object) each such symbol starts an atom of its own, which the
//       linker may move or strip apart from the code that falls into it
//       (measured on this desktop with clang 22: `.L` labels list in the
//       object's symbols, `L` labels do not). A local label is reached only
//       from its own asm block: the assembler resolves a branch to it with
//       no relocation, so on Mach-O nothing keeps a block that branches to
//       one in another function's atom next to it.
//       Apple's assembler also refuses a conditional branch to any label
//       that is not assembler-local ("conditional branch requires
//       assembler-local label. '.Ltask_sched_next' is external": Apple clang
//       17 on the macos-15 runner, wave M1; LLVM's clang 22 on this desktop
//       takes it, so a desktop assembly does not prove this point).
//   BOF3_ALT_ENTRY(label)  a label another function's block branches to (an
//       unconditional `b` alone): Mach-O makes it a symbol that the branch's
//       relocation names, marked .alt_entry, so it neither starts an atom nor
//       is lost to dead stripping while the branch is kept; ELF: `.Llabel`,
//       as before. BOF3_ALT_ENTRY_DEF(label) is its definition: on Mach-O
//       both BOF3_LOCAL(label), for the block's own conditional branches, and
//       the alt entry, at one place; on ELF the one `.Llabel`.
//   BOF3_ASM_HIDDEN(name), BOF3_ASM_FUNCTION(name), BOF3_ASM_SIZE(name)  a
//       global function's visibility, type and size lines: ELF `.hidden`,
//       `.type name, %function`, `.size name, . - name`; Mach-O
//       `.private_extern` for the first and nothing for the other two (it
//       has no symbol type or size). Each ends in a new line.
#if defined(__APPLE__) && defined(__MACH__)
#define BOF3_PAGE(name) BOF3_SYM(name) "@PAGE"
#define BOF3_PAGEOFF(name) BOF3_SYM(name) "@PAGEOFF"
#define BOF3_LOCAL(label) "L" #label
#define BOF3_ALT_ENTRY(label) "l" #label
#define BOF3_ALT_ENTRY_DEF(label) BOF3_LOCAL(label) ":\n" ".alt_entry " BOF3_ALT_ENTRY(label) "\n" BOF3_ALT_ENTRY(label) ":\n\t"
#define BOF3_ASM_HIDDEN(name) ".private_extern " BOF3_SYM(name) "\n\t"
#define BOF3_ASM_FUNCTION(name) ""
#define BOF3_ASM_SIZE(name) ""
#elif defined(__ELF__)
#define BOF3_PAGE(name) BOF3_SYM(name)
#define BOF3_PAGEOFF(name) ":lo12:" BOF3_SYM(name)
#define BOF3_LOCAL(label) ".L" #label
#define BOF3_ALT_ENTRY(label) ".L" #label
#define BOF3_ALT_ENTRY_DEF(label) BOF3_ALT_ENTRY(label) ":\n\t"
#define BOF3_ASM_HIDDEN(name) ".hidden " BOF3_SYM(name) "\n\t"
#define BOF3_ASM_FUNCTION(name) ".type " BOF3_SYM(name) ", %function\n\t"
#define BOF3_ASM_SIZE(name) ".size " BOF3_SYM(name) ", . - " BOF3_SYM(name) "\n\t"
#endif
