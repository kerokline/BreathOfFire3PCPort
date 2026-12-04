// Windows-only by design (docs/linux-round.md, LB1, and "R3: what a Linux
// start-up needs from the PE host"): the hosts are told apart by the main
// module's PE header. The state and the checks of the image's place are the
// portable host.cpp's; this file answers the identity and the base and hands
// them to SetHost. A Linux start-up answers them itself (it mapped the image).
#include "hook/host.h"

#include <windows.h>

#include <cstring>

#include "bof3/symbols.gen.h"
#include "hook/detour.h"
#include "hook/exe_layout.h"
#if defined(BOF3X_BASED)
#include "hook/exe_window.h"
#endif
#include "hook/log.h"

namespace bof3 {

#if defined(BOF3X_BASED)
// The based build (docs/based-image-design.md 3.3, item 2): the executable is
// not the image. The image lies in the window at its word base, ImageBase(),
// which bof3x.dll's .CRT$XCB entry set (exe_window_win32.cpp); the executable
// is a PE32+ without .stub, .game and .pool, wherever the loader put it
// (DYNAMIC_BASE allowed), so its base is logged with %p and never narrowed.
// Its identity is its header: our TimeDateStamp, and no .stub - a narrow
// bof3x.exe, whose image the loader maps at 0x400000, cannot hold a based DLL,
// which would read the window's image and leave the executable's.
// The based build is the one x86-64 build since stage D
// (docs/wide-image-stage-d.md); the other DetectHost below is the 32-bit one.
void DetectHost() {
    const auto* base = reinterpret_cast<const std::uint8_t*>(GetModuleHandleW(nullptr));
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    const bool pe = dos->e_magic == IMAGE_DOS_SIGNATURE && nt->Signature == IMAGE_NT_SIGNATURE;
    const std::uint32_t stamp = pe ? nt->FileHeader.TimeDateStamp : 0;
    if (pe && nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC)
        Fatal("host: the main module at %p has optional-header magic 0x%X, not a PE32+'s 0x%X: the based bof3x.dll "
              "runs in the based x86-64 bof3x.exe alone (docs/based-image-design.md 3.3)",
              static_cast<const void*>(base), (unsigned)nt->OptionalHeader.Magic, (unsigned)IMAGE_NT_OPTIONAL_HDR64_MAGIC);
    if (pe && stamp == image::kTimestamp)
        Fatal("host: the main module is BOF3.exe, which a 64-bit bof3x.dll cannot be hosted in; the hosted build is the "
              "32-bit one (bof3x-launcher --host bof3)");
    if (!pe || stamp != exe_layout::kTimestamp)
        Fatal("the main module at %p (timestamp 0x%lX) is not bof3x.exe (0x%X): every address would be wrong; refusing "
              "to start",
              static_cast<const void*>(base), static_cast<unsigned long>(stamp), (unsigned)exe_layout::kTimestamp);
    if (nt->FileHeader.NumberOfSections > 0 && std::memcmp(IMAGE_FIRST_SECTION(nt)->Name, ".stub\0\0\0", 8) == 0)
        Fatal("host: the main module at %p is the narrow bof3x.exe (its first section is .stub, the image at its own "
              "base); the based bof3x.dll maps the image into its window and runs in the based bof3x.exe alone, which "
              "has no .stub, .game or .pool (docs/based-image-design.md 3.3)",
              static_cast<const void*>(base));
    Log("host: the based bof3x.exe at %p (SizeOfImage 0x%lX); the image in the window at word 0x%X "
        "(docs/based-image-design.md 3.3)",
        static_cast<const void*>(base), static_cast<unsigned long>(nt->OptionalHeader.SizeOfImage), (unsigned)ImageBase());
    // The checks of the place, the state and the log line: the portable part
    // (host.cpp), with the image's word base and its span here - Capcom's
    // sections and .pool, as the POSIX start-up's (exe_host_posix.cpp kSpan).
    SetHost(HostFound{HostKind::Exe, ImageBase(), stamp, window_layout::kImageSpan});
}
#elif defined(__x86_64__)
#error "host_win32.cpp: the x86-64 build is the based one since stage D (docs/wide-image-stage-d.md); the narrow 64-bit DetectHost is retired"
#else
void DetectHost() {
    // The main module's base as the 32-bit word every place is built on
    // (image_base.h), a 32-bit process's address.
    const auto* base = reinterpret_cast<const std::uint8_t*>(GetModuleHandleW(nullptr));
    const auto at = Low32(base);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    // The 32-bit DLL's main module is a PE32: BOF3.exe, or the PE32
    // bof3x.exe (IMAGE_NT_HEADERS is IMAGE_NT_HEADERS32 here).
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    const bool pe = dos->e_magic == IMAGE_DOS_SIGNATURE && nt->Signature == IMAGE_NT_SIGNATURE;
    const std::uint32_t stamp = pe ? nt->FileHeader.TimeDateStamp : 0;
    HostKind kind = HostKind::Bof3;
    // The exe host by its identity alone (docs/relocatable-image-design.md
    // 1.3): our timestamp and .stub at its RVA, wherever the header based it.
    if (pe && at == image::kBase && stamp == image::kTimestamp && nt->OptionalHeader.SizeOfImage == image::kSizeOfImage) {
        kind = HostKind::Bof3;
    } else if (pe && stamp == exe_layout::kTimestamp && nt->FileHeader.NumberOfSections > 0 &&
               std::memcmp(IMAGE_FIRST_SECTION(nt)->Name, ".stub\0\0\0", 8) == 0 &&
               IMAGE_FIRST_SECTION(nt)->VirtualAddress == exe_layout::kStubVa - exe_layout::kImageBase) {
        kind = HostKind::Exe;
    } else {
        Fatal("the main module at %p (timestamp 0x%lX) is neither BOF3.exe (0x%X) nor bof3x.exe (0x%X): every "
              "address would be wrong; refusing to start",
              static_cast<const void*>(base), static_cast<unsigned long>(stamp), (unsigned)image::kTimestamp,
              (unsigned)exe_layout::kTimestamp);
    }
    // The checks of the place, the state and the log line: the portable part
    // (host.cpp). SizeOfImage is the exe host's linked span there.
    SetHost(HostFound{kind, at, stamp, static_cast<std::uint32_t>(nt->OptionalHeader.SizeOfImage)});
}
#endif

// detour.h's VerifyImage: the hosted build's check of BOF3.exe's header. It
// lived in detour.cpp until the Linux round's R3 moved it to host.cpp, beside
// the other reader of the main module's PE header, so that detour.cpp
// compiles for a system without one (docs/linux-round.md); here since the
// split of host.cpp (stage LC, wave A). Unchanged.
void VerifyImage() {
#if defined(__x86_64__)
    Fatal("VerifyImage in the 64-bit DLL: BOF3.exe is a 32-bit process, which never hosts this DLL "
          "(docs/x64-build-round.md 2; the hosted build is bof3x-launcher --host bof3, 32-bit)");
#else
    auto* base = reinterpret_cast<const std::uint8_t*>(GetModuleHandleW(nullptr));
    if (reinterpret_cast<std::uintptr_t>(base) != image::kBase)
        Fatal("main module is at %p, not 0x%X: this is not BOF3.exe, or it was rebased",
              (void*)base, (unsigned)image::kBase);
    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->FileHeader.TimeDateStamp != image::kTimestamp ||
        nt->OptionalHeader.SizeOfImage != image::kSizeOfImage)
        Fatal("main module is not the BOF3.exe that symbols.toml describes "
              "(timestamp 0x%lX size 0x%lX, expected 0x%X / 0x%X). Every address "
              "would be wrong; refusing to patch.",
              nt->FileHeader.TimeDateStamp, nt->OptionalHeader.SizeOfImage,
              (unsigned)image::kTimestamp, (unsigned)image::kSizeOfImage);
    Log("image verified: base 0x%X timestamp 0x%X", (unsigned)image::kBase,
        (unsigned)image::kTimestamp);
#endif
}

}  // namespace bof3
