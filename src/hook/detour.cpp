#include "hook/detour.h"

#include <cstdint>
#include <cstring>

#include "bof3/symbols.gen.h"
#include "hook/behaviour.h"
#include "hook/bind.h"
#include "hook/code_bytes.h"
#include "common/code_names.h"
#include "hook/exe_layout.h"
#include "hook/host.h"
#include "hook/log.h"
#include "os/env.h"
#include "os/memory.h"

namespace bof3 {
namespace {

// E8/E9 rel32: one opcode byte and a displacement counted from the end of the
// five-byte instruction. Also the length of a CALL rel32.
constexpr unsigned kJmpLen = 5;

int g_enabled = 0;
int g_disabled = 0;

// Every address passed to Inject, both directions, for IsOwned.
constexpr int kMaxOwned = 16384;  // 4,096 hit at 4,097 ours (round 10 SC5 merge, 2026-09-27); ~10,200 real functions in the exe
std::uint32_t g_owned[kMaxOwned];
bool g_owned_on[kMaxOwned];  // true where the detour is ON (not left original)

// A name, `*` for every name, or `-NAME` to take one back out: `*,-LoadDatFile`
// is every name but LoadDatFile. An exclusion wins wherever it stands.
bool NameListed(const char* list, const char* name) {
    size_t len = std::strlen(name);
    bool listed = false;
    for (const char* p = list; *p;) {
        while (*p == ',' || *p == ' ') ++p;
        const char* end = p;
        while (*end && *end != ',' && *end != ' ') ++end;
        size_t n = static_cast<size_t>(end - p);
        if (n == len + 1 && *p == '-' && std::memcmp(p + 1, name, len) == 0) return false;
        if ((n == 1 && *p == '*') || (n == len && std::memcmp(p, name, len) == 0)) listed = true;
        p = end;
    }
    return listed;
}

const char* OriginalList() {
    static char list[8192];  // a whole round of takeovers fits: 119 names is 2,061 characters
    static bool read = false;
    if (!read) {
        std::uint32_t n = bof3::os::GetEnv("BOF3X_ORIGINAL", list, sizeof list);
        if (n >= sizeof list) Fatal("BOF3X_ORIGINAL is longer than %u bytes", (unsigned)sizeof list);
        if (n == 0) list[0] = '\0';
        read = true;
    }
    return list;
}

bool WantsOriginal(const char* name) {
    const char* list = OriginalList();
    return *list && NameListed(list, name);
}

// BOF3X_OFF, the player's switch (docs/launcher-settings.md, "off="): the same
// list syntax as BOF3X_ORIGINAL, read by both hosts, for code names only - the
// first argument of a PatchBytes or a RetargetCall, whose original behaviour
// is in our code already. Read once: injection runs on one thread, and the
// environment does not change under it. Empty when unset.
const char* OffList() {
    static char list[8192];
    static bool read = false;
    if (!read) {
        std::uint32_t n = bof3::os::GetEnv("BOF3X_OFF", list, sizeof list);
        if (n >= sizeof list) Fatal("BOF3X_OFF is longer than %u bytes", (unsigned)sizeof list - 1);
        if (n == 0) list[0] = '\0';
        read = true;
    }
    return list;
}

bool WantsOff(const char* name) { return NameListed(OffList(), name); }

// True if `name` itself stands in the list, bare or as `-name` - not only
// through `*`. For the names BOF3X_OFF must not take (a detour's).
bool NameNamed(const char* list, const char* name) {
    size_t len = std::strlen(name);
    for (const char* p = list; *p;) {
        while (*p == ',' || *p == ' ') ++p;
        const char* end = p;
        while (*end && *end != ',' && *end != ' ') ++end;
        size_t n = static_cast<size_t>(end - p);
        if (n > 0 && *p == '-') ++p, --n;
        if (n == len && std::memcmp(p, name, len) == 0) return true;
        p = end;
    }
    return false;
}

// True if the n characters at `s` are one of the code names src/ has - the
// generated list (code_names.h, tools/ledger_switches.py), sorted by strcmp.
bool KnownCodeName(const char* s, size_t n) {
    int lo = 0, hi = code_names::kCount;
    while (lo < hi) {
        const int mid = (lo + hi) / 2;
        const char* k = code_names::kNames[mid];
        int c = std::strncmp(k, s, n);
        if (c == 0) c = k[n] == '\0' ? 0 : 1;
        if (c == 0) return true;
        if (c < 0) lo = mid + 1; else hi = mid;
    }
    return false;
}

// Every code name a PatchBytes or a (not instrument) RetargetCall asked for,
// once each, with the variable that turned it off (null: on). InjectReport
// checks BOF3X_OFF's names against this. 83 names in src/ on 2026-10-28.
struct CodeName {
    const char* name;
    const char* off;
};
constexpr int kMaxCodeNames = 512;
CodeName g_code[kMaxCodeNames];
int g_code_count = 0;

// The variable that turns the code name `name` off - "BOF3X_ORIGINAL" (the
// hosted A/B switch, unchanged), "BOF3X_OFF" (the player's), or null for on.
// A name listed in both is BOF3X_ORIGINAL's, as before BOF3X_OFF existed.
const char* CodeOff(const char* name) {
    const char* off = WantsOriginal(name) ? "BOF3X_ORIGINAL" : WantsOff(name) ? "BOF3X_OFF" : nullptr;
    for (int i = 0; i < g_code_count; ++i)
        if (std::strcmp(g_code[i].name, name) == 0) return off;
    if (g_code_count == kMaxCodeNames) Fatal("%s: more than %d code names", name, kMaxCodeNames);
    // The list BOF3X_OFF is checked against must hold every name the code
    // asks for; a name it lacks is a stale src/common/code_names.h.
    if (!KnownCodeName(name, std::strlen(name)))
        Fatal("%s: a PatchBytes or RetargetCall name that src/common/code_names.h does not list; "
              "run python tools/ledger_switches.py and rebuild",
              name);
    g_code[g_code_count++] = {name, off};
    return off;
}

// The hosted mode's writers into Capcom's code - WriteJmp, CloneOriginal - and
// its image check (VerifyImage, host.cpp since the Linux round's R3: it reads
// the main module's PE header, and this file is portable) exist in the 32-bit DLL alone: the hosted build is 32-bit
// for ever (docs/x64-build-round.md 2), a 64-bit bof3x.dll is never inside
// BOF3.exe's process (host.cpp DetectHost refuses the identity), and the exe
// host writes no code in either width (Inject, RetargetCall and PatchBytes
// below take their exe-host branch before reaching these). The 64-bit DLL
// keeps the files (the exe host shares their other functions,
// docs/x64-build-round.md 3 "XA4 as run") and makes each writer a Fatal, so
// a path this reasoning missed stops by name rather than patching a 32-bit
// jmp into a 64-bit process.

// `jmp to` (E9 rel32) over the first five bytes at `at`, protection restored.
void WriteJmp(const char* name, std::uint8_t* at, const std::uint8_t* to) {
#if !defined(__i386__)   // every 64-bit build, x86-64 and ARM64: the E9 writer below is i386's alone
    Fatal("%s: WriteJmp(%p -> %p) in the 64-bit DLL, which is never hosted in BOF3.exe and writes no code "
          "(docs/x64-build-round.md 2)",
          name, (void*)at, (const void*)to);
#else
    os::ProtSave old;
    if (!os::MemProtect(at, kJmpLen, os::Prot::ReadWriteExec, &old))
        Fatal("%s: MemProtect(%p) failed, error %lu", name, (void*)at, (unsigned long)os::LastError());
    std::int32_t rel = static_cast<std::int32_t>(to - (at + kJmpLen));
    at[0] = 0xE9;
    std::memcpy(at + 1, &rel, sizeof rel);
    os::MemRestore(at, kJmpLen, old);
    bof3::os::FlushCode(at, kJmpLen);
#endif
}

}  // namespace

void Inject(const char* name, std::uint32_t original, void* ours, bool instrument) {
    // `original` is a VA, a name. Hosted the jmp goes at it, in BOF3.exe's
    // code. In the exe host there is no code to write: .stub is the no-access
    // trap, and every place of the VA - a code word of .data, a Code() of
    // ours - is already its place in the bind table, a jmp to the function that must
    // be this one (bind.cpp; docs/relocatable-image-design.md 4.1). The pair
    // is recorded, as hosted, for IsOwned and IsEnabled.
    auto* orig = Wide(std::uint8_t*, Img(original));
    auto* mine = static_cast<std::uint8_t*>(ours);
    if (!InCode(original)) Fatal("%s: Inject at 0x%08X, outside Capcom's code range", name, (unsigned)original);
    if (g_enabled + g_disabled == kMaxOwned) Fatal("%s: more than %d injected functions", name, kMaxOwned);
    // BOF3X_OFF takes code names only: a detour's original behaviour is
    // Capcom's function, which the player's build does not have. `*` does not
    // reach a detour; a detour named in the list stops the game here.
    if (!instrument && NameNamed(OffList(), name))
        Fatal("BOF3X_OFF names %s, which is a detour. BOF3X_OFF turns off code names only. "
              "To run Capcom's original function, use BOF3X_ORIGINAL=%s in the hosted build "
              "(bof3x-launcher --host bof3).",
              name, name);
    g_owned[g_enabled + g_disabled] = original;
    g_owned_on[g_enabled + g_disabled] = instrument || !WantsOriginal(name);
    if (IsExeHost()) {
        // BOF3X_ORIGINAL is refused in this host (exe_host.cpp), so every
        // Inject is on; an instrument wraps Capcom's code, which is not here.
        if (instrument) Fatal("%s: an instrument Inject at 0x%08X in bof3x.exe, which maps no code of Capcom's", name, (unsigned)original);
        Bind_Check(name, original, ours);
        ++g_enabled;
        Log("inject  ON   %-24s original 0x%08X = ours %p (bound)", name, (unsigned)original, ours);
        return;
    }
    if (!g_owned_on[g_enabled + g_disabled]) {
        WriteJmp(name, mine, orig);
        ++g_disabled;
        Log("inject  OFF  %-24s ours %p -> original 0x%08X", name, ours, (unsigned)original);
    } else {
        Operands_BeforeJmp(original);   // hosted: values of ours under these five bytes, compared while the code holds them
        WriteJmp(name, orig, mine);
        ++g_enabled;
        Log("inject  ON   %-24s original 0x%08X -> ours %p", name, (unsigned)original, ours);
    }
}

bool RetargetCall(const char* name, std::uint32_t site, std::uint32_t expected, void* ours, bool instrument) {
    // The exe host has no Capcom code at `site`: nothing is written. The
    // divergence that re-aims the call keeps which draw it chose as a value of
    // its own from this answer, and its screens read that
    // (docs/operand-store.md); hosted, Operands_Check compares it with the call.
    const bool exe = IsExeHost();
    if (exe && !InCode(site)) Fatal("%s: RetargetCall at 0x%08X, outside Capcom's code", name, (unsigned)site);
    auto* at = Wide(std::uint8_t*, Img(site));   // hosted only: the identity
    std::int32_t rel = 0;
    if (!exe) {
        std::memcpy(&rel, at + 1, sizeof rel);
        // E8 rel32 is CALL; only the displacement is rewritten below.
        if (at[0] != 0xE8 || site + kJmpLen + static_cast<std::uint32_t>(rel) != expected)
            Fatal("%s: 0x%08X is not a call to 0x%08X", name, (unsigned)site, (unsigned)expected);
    }
    if (const char* off = instrument ? nullptr : CodeOff(name)) {
        Log("retarget OFF %-24s call at 0x%08X left on 0x%08X (%s)", name, (unsigned)site, (unsigned)expected, off);
        return false;
    }
    if (exe) {
        Log("retarget ON  %-24s call at 0x%08X: 0x%08X -> ours %p (a value of ours; no code in this host)", name,
            (unsigned)site, (unsigned)expected, ours);
        return true;
    }
    os::ProtSave old;
    if (!os::MemProtect(at, kJmpLen, os::Prot::ReadWriteExec, &old))
        Fatal("%s: MemProtect(%p) failed, error %lu", name, (void*)at, (unsigned long)os::LastError());
    rel = static_cast<std::int32_t>(static_cast<std::uint8_t*>(ours) - (at + kJmpLen));
    std::memcpy(at + 1, &rel, sizeof rel);
    os::MemRestore(at, kJmpLen, old);
    bof3::os::FlushCode(at, kJmpLen);
    Log("retarget ON  %-24s call at 0x%08X: 0x%08X -> ours %p", name, (unsigned)site, (unsigned)expected, ours);
    return true;
}

bool PatchBytes(const char* name, std::uint32_t address, const std::uint8_t* expected,
                const std::uint8_t* replacement, std::uint32_t count) {
    // An operand inside Capcom's code, in the exe host: nothing to write. The divergence keeps the value it
    // writes as its own from this answer, and our readers read that (docs/operand-store.md); .stub is never
    // written (the no-access trap, exe_host.cpp TrapStub). Outside the code range (a .data byte, a switch of ours) both hosts write.
    const bool code = InCode(address) || InCode(address + count - 1);
    const bool exe = IsExeHost() && code;
    if (exe && !(InCode(address) && InCode(address + count - 1)))
        Fatal("%s: %u bytes at 0x%08X straddle the end of Capcom's code", name, (unsigned)count, (unsigned)address);
    // `address` is a VA of the image - code, or a .data byte, which in the exe host moves with the image: its
    // place is Img(address) - or a switch of ours, a byte of our DLL, which is its own place. Told apart by the
    // linked span 0x400000..kOwnVa, which nothing of ours lies in (the executable holds it at 0x400000; at another
    // base the developer launcher's reservation, and exe_host.cpp's Fence is a Fatal on any module in the span).
    const bool linked = address >= image::kBase && address < exe_layout::kOwnVa;
    auto* at = Wide(std::uint8_t*, linked ? Img(address) : address);
    if (!exe && std::memcmp(at, expected, count) != 0)
        Fatal("%s: the %u bytes at 0x%08X are not the ones expected", name, (unsigned)count, (unsigned)address);
    if (const char* off = CodeOff(name)) {
        Log("patch   OFF  %-24s %u bytes at 0x%08X left alone (%s)", name, (unsigned)count, (unsigned)address, off);
        return false;
    }
    if (exe) {
        Log("patch   ON   %-24s %u bytes at 0x%08X (a value of ours; no code in this host)", name, (unsigned)count,
            (unsigned)address);
        return true;
    }
    os::ProtSave old;
#if defined(BOF3X_BASED)   // every host is the exe host (host_win32.cpp, exe_host_posix.cpp), so code took the branch above
    constexpr os::Prot kWrite = os::Prot::ReadWrite;   // a data byte of the window: nothing executes it, and W^X refuses RWX
#else
    constexpr os::Prot kWrite = os::Prot::ReadWriteExec;   // hosted: Capcom's code bytes as well as data
#endif
    if (!os::MemProtect(at, count, kWrite, &old))
        Fatal("%s: MemProtect(%p) failed, error %lu", name, (void*)at, (unsigned long)os::LastError());
    std::memcpy(at, replacement, count);
    os::MemRestore(at, count, old);
    bof3::os::FlushCode(at, count);
    Log("patch   ON   %-24s %u bytes at 0x%08X", name, (unsigned)count, (unsigned)address);
    return true;
}

#if defined(BOF3X_BASED)
// The native form, for a switch of ours (detour.h; docs/based-image-design.md
// 5.5). The other builds inline it over the word form above; here our module
// lies outside the 4 GB window, where Low32 is a Fatal, so it has this body.
// It is the word form's non-code path with the address already a place:
//
//   * No linked-span test and no Img(): `ours` is a byte of our module, its
//     own place, never a VA of the image.
//   * No InCode test and no exe-host branch: a switch of ours is never
//     Capcom's code, so the word form's `exe` is false for it in both hosts
//     and the bytes are compared and written in both.
//   * No MemProtect, MemRestore or FlushCode. The word form wraps every write
//     in them because one body serves code and data. A switch is a variable
//     of ours in .data or .bss (`std::uint8_t g_on = 0;` and its kin, written
//     by our code as well as here), so its page is already read-write, and
//     nothing executes it. Raising it to read-write-execute would map a data
//     page of ours executable for no reason, and a system that refuses a
//     writable page made executable (W^X) would turn it into a Fatal here.
//     A switch declared const, in read-only data, faults on the write below:
//     loud, at its PatchBytes, and a bug of its declaration.
//   * The compare and the write go one byte at a time through the volatile
//     pointer the caller gave: memcmp and memcpy would drop the qualifier.
//     Injection runs on one thread (OffList above).
//   * The log lines print the place with %p; the name is the same.
bool PatchBytes(const char* name, const volatile void* ours, const std::uint8_t* expected,
                const std::uint8_t* replacement, std::uint32_t count) {
    auto* at = static_cast<volatile std::uint8_t*>(const_cast<volatile void*>(ours));
    for (std::uint32_t i = 0; i < count; ++i)
        if (at[i] != expected[i])
            Fatal("%s: the %u bytes at %p are not the ones expected", name, (unsigned)count,
                  const_cast<const void*>(ours));
    if (const char* off = CodeOff(name)) {
        Log("patch   OFF  %-24s %u bytes at %p left alone (%s)", name, (unsigned)count, const_cast<const void*>(ours),
            off);
        return false;
    }
    for (std::uint32_t i = 0; i < count; ++i) at[i] = replacement[i];
    Log("patch   ON   %-24s %u bytes at %p", name, (unsigned)count, const_cast<const void*>(ours));
    return true;
}
#endif

void* CloneOriginal(const char* name, std::uint32_t original, std::uint32_t size,
                    const CloneCall* calls, int n_calls) {
    // RefuseHostedSwitches (exe_host.cpp) stops BOF3X_SHADOW before this can
    // be reached in the exe host; a clone asked for without it is a module
    // that clones outside the fuzz, and there is nothing to copy.
    if (IsExeHost()) Fatal("%s: CloneOriginal(0x%08X) in bof3x.exe, which maps no code of Capcom's to copy", name, (unsigned)original);
#if !defined(__i386__)   // every 64-bit build, x86-64 and ARM64: the copy below is i386 code's
    // The 64-bit DLL builds no fuzz file (CMakeLists.txt) and is never hosted
    // (host.cpp): nothing of Capcom's to clone, whatever asked.
    (void)size, (void)calls, (void)n_calls;
    Fatal("%s: CloneOriginal(0x%08X) in the 64-bit DLL, which is never hosted in BOF3.exe (docs/x64-build-round.md 2)", name,
          (unsigned)original);
#else
    auto* orig = Wide(const std::uint8_t*, original);
    if (IsOwned(original)) Fatal("%s: CloneOriginal after Inject - the entry is already a jmp", name);
    // A tracer or debugger patch at the entry would be copied as a relative
    // jmp or a breakpoint (CC, int3), and run wrong from the new address. A function
    // whose first instruction is its own call (0x517200 is a list of calls)
    // starts with E8 legitimately, and one whose whole body is a tail jump
    // (0x595B30, five bytes, is Window_FreeState) starts with E9: both are
    // allowed when `calls` re-aims offset 0, which says the caller read that
    // byte in the disassembly as the original's own transfer - the copy then
    // holds a call or a jmp to the new target either way.
    bool entry_call_named = false;
    for (int i = 0; i < n_calls; ++i) entry_call_named = entry_call_named || calls[i].offset == 0;
    if (((orig[0] == 0xE9 || orig[0] == 0xE8) && !entry_call_named) || orig[0] == 0xCC)
        Fatal("%s: entry 0x%08X is already patched (%02X), cannot clone", name, (unsigned)original, orig[0]);
    void* copy = os::MemAlloc(nullptr, size, os::Prot::ReadWriteExec);
    if (!copy) Fatal("%s: MemAlloc(%u) failed, error %lu", name, (unsigned)size, (unsigned long)os::LastError());
    std::memcpy(copy, orig, size);
    for (int i = 0; i < n_calls; ++i) {
        const std::uint32_t at = calls[i].offset;
        // E8 call or E9 tail jump: the same rel32, re-aimed the same way.
        if (at + kJmpLen > size || (orig[at] != 0xE8 && orig[at] != 0xE9))
            Fatal("%s: no relative call or jmp at +0x%X to re-aim", name, (unsigned)at);
        std::int32_t rel;
        std::memcpy(&rel, orig + at + 1, sizeof rel);
        // Where the site reaches now. A site already re-aimed - by the tracer,
        // or by a RetargetCall that moved it to ours - would be copied as a
        // call to that code, so it is refused: against `expected` when the
        // caller says what the original called, and for "where the original
        // called" when it leaves the image. An entry Inject has patched (an
        // E9 there is ours; a BOF3X_ORIGINAL entry is not patched) is only
        // noted: it is an earlier module's function, already checked against
        // its own copy, and the same code on both sides of this comparison -
        // a module's own functions are not injected until its fuzz has run.
        const std::uint8_t* const callee = orig + at + kJmpLen + rel;
        const auto callee_va = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(callee));
        if (calls[i].expected != 0 && callee_va != calls[i].expected)
            Fatal("%s: the call at +0x%X reaches 0x%08X, not 0x%08X: the site is re-aimed already, cannot clone", name,
                  (unsigned)at, (unsigned)callee_va, (unsigned)calls[i].expected);
        if (!calls[i].target) {
            if (callee_va < image::kBase || callee_va >= image::kBase + image::kSizeOfImage)
                Fatal("%s: the call at +0x%X leaves the image (0x%08X): re-aimed already, cannot clone", name,
                      (unsigned)at, (unsigned)callee_va);
            if (IsOwned(callee_va) && callee[0] == 0xE9)
                Log("shadow      %-24s the call at +0x%X reaches 0x%08X, which is ours: the same code on both sides",
                      name, (unsigned)at, (unsigned)callee_va);
        }
        const std::uint8_t* target = calls[i].target ? static_cast<const std::uint8_t*>(calls[i].target) : callee;
        rel = static_cast<std::int32_t>(target - (static_cast<std::uint8_t*>(copy) + at + kJmpLen));
        std::memcpy(static_cast<std::uint8_t*>(copy) + at + 1, &rel, sizeof rel);
    }
    bof3::os::FlushCode(copy, size);
    Log("shadow      %-24s original 0x%08X cloned to %p, %u bytes", name, (unsigned)original, copy, (unsigned)size);
    return copy;
#endif
}

#if defined(__i386__)   // every other target: a constant false in detour.h (no shadow fuzz but i386's)
bool WantsShadow(const char* name) {
    static char list[8192];  // a whole round of takeovers fits: 119 names is 2,061 characters
    static bool read = false;
    if (!read) {
        std::uint32_t n = bof3::os::GetEnv("BOF3X_SHADOW", list, sizeof list);
        if (n >= sizeof list) Fatal("BOF3X_SHADOW is longer than %u bytes", (unsigned)sizeof list);
        if (n == 0) list[0] = '\0';
        read = true;
    }
    return *list && NameListed(list, name);
}
#endif

bool IsOwned(std::uint32_t original) {
    for (int i = 0; i < g_enabled + g_disabled; ++i)
        if (g_owned[i] == original) return true;
    return false;
}

int OwnedCount() { return g_enabled + g_disabled; }

std::uint32_t OwnedAddress(int i) { return g_owned[i]; }

bool OwnedEnabled(int i) { return g_owned_on[i]; }

// An address IsEnabled was asked about before any Inject named it. The answer
// then is "not ours", whatever the bind decides later: a check that runs before
// the bind it tests reads a wrong answer and says nothing. InjectReport stops
// the game for each one that an Inject named afterwards (the source-layout
// round's stage B put five cheat checks and two switches' checks ahead of their
// binds this way, and nothing said so until the switch was set).
namespace {
constexpr int kMaxEarly = 64;
std::uint32_t g_early[kMaxEarly];
int g_early_count = 0;
bool g_early_closed = false;
}  // namespace

// detour.h: the same answer as CodeOff, without counting the name as asked
// for. A start-up question: WantsOriginal's list is 8 KB of stack, so a caller
// keeps the answer (cheats.cpp) and does not ask during play.
const char* CodeNameOff(const char* name) {
    return WantsOriginal(name) ? "BOF3X_ORIGINAL" : WantsOff(name) ? "BOF3X_OFF" : nullptr;
}

bool IsEnabled(std::uint32_t original) {
    for (int i = 0; i < g_enabled + g_disabled; ++i)
        if (g_owned[i] == original) return g_owned_on[i];
    if (!g_early_closed) {
        bool have = false;
        for (int i = 0; i < g_early_count; ++i) have = have || g_early[i] == original;
        if (!have) {
            if (g_early_count == kMaxEarly) Fatal("IsEnabled: more than %d addresses asked about before any Inject named them", kMaxEarly);
            g_early[g_early_count++] = original;
        }
    }
    return false;
}

void InjectReport() {
    g_early_closed = true;
    int early = 0;
    for (int i = 0; i < g_early_count; ++i)
        if (IsOwned(g_early[i])) {
            Log("IsEnabled(0x%X) was asked before the Inject that names it", (unsigned)g_early[i]);
            ++early;
        }
    if (early) Fatal("%d IsEnabled checks ran before the bind they test (the lines above): each read \"not ours\"", early);
    Log("inject: %d ours, %d left original by BOF3X_ORIGINAL", g_enabled, g_disabled);
    int by_original = 0, by_off = 0;
    for (int i = 0; i < g_code_count; ++i) {
        if (!g_code[i].off) continue;
        if (std::strcmp(g_code[i].off, "BOF3X_ORIGINAL") == 0) ++by_original; else ++by_off;
    }
    Log("code names: %d asked for, %d off by BOF3X_ORIGINAL, %d off by BOF3X_OFF", g_code_count, by_original, by_off);
    // Every name BOF3X_OFF gives (bare or after `-`) must be a code name: a
    // misspelt name or an instrument hook would otherwise do nothing and say
    // nothing (CLAUDE.md rule 4), so it stops the game. A code name of
    // src/ (code_names.h) that this start did not ask for is a change not in
    // force under these settings - a language layout under another language,
    // the wide mode, the point filter, a cheat: logged, and the game runs.
    const char* list = OffList();
    if (*list) Log("BOF3X_OFF=%s", list);
    for (const char* p = list; *p;) {
        while (*p == ',' || *p == ' ') ++p;
        const char* end = p;
        while (*end && *end != ',' && *end != ' ') ++end;
        const char* q = p;
        if (q < end && *q == '-') ++q;
        const size_t n = static_cast<size_t>(end - q);
        if (end > p && !(end - p == 1 && *p == '*')) {
            bool asked = false;
            for (int i = 0; i < g_code_count && !asked; ++i)
                asked = std::strlen(g_code[i].name) == n && std::memcmp(g_code[i].name, q, n) == 0;
            if (!asked && n > 0 && KnownCodeName(q, n))
                Log("BOF3X_OFF: %.*s is not active in this start (its change is off with these settings: "
                    "the language, the wide mode, the filter or a cheat), so it has nothing to turn off",
                    (int)n, q);
            else if (!asked && n > 0 && KnownBehaviour(q, n))
                // a mod behaviour (behaviour.h, docs/mods.md 11): off unless BOF3X_ON asks, and BOF3X_OFF
                // keeps it off even then - Behaviour_Read said which
                Log("BOF3X_OFF: %.*s is a behaviour, so it stays off in this start", (int)n, q);
            else if (!asked)
                Fatal("BOF3X_OFF names \"%.*s\", which is not a code name. "
                      "Use a code name from the ledger's Switch: lines (python tools/ledger_switches.py).",
                      (int)(end - p), p);
        }
        p = end;
    }
    Operands_Check("after InjectAll");
    Bind_Report();
}

}  // namespace bof3
