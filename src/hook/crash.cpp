// The crash report, the portable half (docs/linux-round.md unit LB7): the
// `CRASH n:` lines of bof3x.log, from the facts a catcher hands over
// (crash_report.h). The catchers are per system: crash_win32.cpp (a vectored
// exception handler, MiniDumpWriteDump) and crash_posix.cpp (signals on an
// alternate stack; no minidump, and its report says so).
//
// BOF3X_CRASH_TEST=<seconds> faults on purpose that long after start-up, on
// either system, to see the reporter work: a read of address 0x10.
// tools/crash_report.py reads the dump (Windows) or these lines (--log).
#include "hook/crash.h"

#include <cxxabi.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <new>
#include <thread>
#include <typeinfo>

#include "bof3/symbols.gen.h"
#include "common/image_base.h"
#include "hook/bind.h"
#include "hook/crash_aarch64.h"
#include "hook/crash_report.h"
#include "hook/host.h"
#include "hook/log.h"
#include "hook/statehash.h"

#if defined(__x86_64__) && !defined(BOF3X_BASED)
#error "crash.cpp: the x86-64 build is the based one since stage D (docs/wide-image-stage-d.md); the narrow 64-bit report is retired"
#endif

namespace bof3::crash {
namespace {

// Addresses are native (std::uintptr_t; docs/x64-build-design.md 11): a fault
// in a system DLL lies at 0x7FFA... on x86-64 and is named, not truncated.
// On the 32-bit build Capcom's code range and the image's are 32-bit words,
// and a native value is compared against them whole.
//
// The based build (docs/based-image-design.md 8), the one x86-64 build since
// stage D: the image lies in the window, at g_window + its word, and every
// range here is native; an address in the window is named by its word, never
// by its low 32 bits alone.
#if defined(BOF3X_BASED)
std::uintptr_t g_text_lo = 0, g_text_hi = 0;   // Capcom's code range: the trap's words in the window, native
#else
std::uint32_t g_text_lo = 0, g_text_hi = 0;   // places: Capcom's code range as this host maps it
#endif
std::uintptr_t g_engine_lo = 0, g_engine_hi = 0;
std::uintptr_t g_image_lo = 0, g_image_hi = 0;   // the game's image
char g_tag[80] = "";                             // "  (bof3x.dll)": a stack word in the engine

bool InCode(std::uintptr_t v) {
    return (v >= g_text_lo && v < g_text_hi) || (v >= g_engine_lo && v < g_engine_hi);
}

#if defined(BOF3X_BASED)
// Whether a native address lies in the window, and its word there.
bool InWindow(std::uintptr_t a) { return a - image::g_window <= 0xFFFFFFFFu; }
std::uint32_t WindowWord(std::uintptr_t a) { return static_cast<std::uint32_t>(a - image::g_window); }

// " (VA 0x...)" for a place in the game's image: in the window its native
// address is never its VA, so always (tools/crash_report.py names the VA).
const char* VaOf(std::uintptr_t a, char* out, size_t cap) {
    out[0] = '\0';
    if (a >= g_image_lo && a < g_image_hi)
        std::snprintf(out, cap, " (VA 0x%08X)", (unsigned)(WindowWord(a) - ImageBase() + image::kBase));
    return out;
}
#else
// " (VA 0x...)" for a place in the game's image when it lies elsewhere than
// 0x400000 (docs/relocatable-image-design.md 8): the logs, symbols.toml and
// tools/crash_report.py speak VAs. Empty otherwise.
const char* VaOf(std::uintptr_t a, char* out, size_t cap) {
    out[0] = '\0';
    if (a >= g_image_lo && a < g_image_hi && ImageBase() != image::kBase)
        std::snprintf(out, cap, " (VA 0x%08X)", (unsigned)(a - ImageBase() + image::kBase));
    return out;
}
#endif

// A stack word is a plausible return address if it points into code and the
// bytes before it are a call: E8 rel32, or FF /2 in its 2-, 3- and 6-byte forms.
// Only the FF opcode byte is tested, not the /2 in ModRM, so this is a filter
// that lets some non-calls through - a scan, not a walk. The same bytes on
// x86-64 (a REX prefix before FF leaves the FF where the 3-byte test looks).
bool AfterCall(std::uintptr_t v) {
#if defined(__i386__) || defined(__x86_64__)
    std::uint8_t b[6];
    if (!InCode(v) || !Peek(v - 6, b, sizeof b)) return false;
    return b[1] == 0xE8 || b[4] == 0xFF || b[3] == 0xFF || b[0] == 0xFF;
#elif defined(__aarch64__)
    // A64: instructions are 4-byte words, so a return address is aligned and
    // the word before it a BL or BLR (crash_aarch64.h IsCall). Exact, not a
    // filter: a word passes only if the one before it is a call.
    std::uint32_t insn;
    if (v % 4 != 0 || !InCode(v) || !Peek(v - 4, &insn, sizeof insn)) return false;
    return a64::IsCall(insn);
#else
#error "crash.cpp: no call encoding for this architecture"
#endif
}

#if !defined(__APPLE__)
const char* SignalName(std::uint32_t s) {
    // The numbers are Linux's (x86, x86-64, aarch64 alike), the catcher's five.
    switch (s) {
        case 4: return "SIGILL";
        case 6: return "SIGABRT";
        case 7: return "SIGBUS";
        case 8: return "SIGFPE";
        case 11: return "SIGSEGV";
        default: return "a signal";
    }
}
#endif

#if defined(BOF3X_BASED)
// An access to a word of the window, named by what lies at the word
// (docs/based-image-design.md 8; the ranges: docs/based-image-code-words.md
// 2.1). An address outside the window is named by Where, as on every build.
void NameWindowWord(long n, Access access, std::uint32_t word) {
    const char* what = access == Access::Execute ? "a call or jump to" : "an access to";
    const std::uint32_t tokens_lo = Bind_TableLo(), tokens_hi = Bind_TableHi();
    if (word >= Img(CodeLo()) && word < Img(CodeHi())) {
        // the trap, as on the narrow builds: .stub is no-access
        const std::uint32_t va32 = word - ImageBase() + image::kBase;
        std::uint32_t start = 0;
        const char* fn = Bind_FuncName(va32, &start);
        Log("CRASH %ld: the trap - %s VA 0x%08X, %s+0x%X: a code value no function of ours stands for (the bind "
            "table, symbols.toml impl)",
            n, what, (unsigned)va32, fn ? fn : "no [[func]]", (unsigned)(va32 - start));
    } else if (tokens_lo && word >= tokens_lo && word < tokens_hi) {
        // a bound VA's token: the range is closed, so a code word was read as
        // data, or called without CodeFn
        const std::uint32_t va32 = Bind_VaOf(word);
        std::uint32_t start = 0;
        const char* fn = va32 ? Bind_FuncName(va32, &start) : nullptr;
        Log("CRASH %ld: a code word - %s the token 0x%08X, VA 0x%06X, %s+0x%X: a code word read as data, or called "
            "without CodeFn",
            n, what, (unsigned)word, (unsigned)(word & 0xFFFFFFu), fn ? fn : va32 ? "no [[func]]" : "no bound VA",
            (unsigned)(va32 - start));
    } else if (char own[300]; OwnPageWord(word, own, sizeof own)) {
        // the own page: the entry's function, from g_own (Bind_OwnEntry)
        Log("CRASH %ld: a code word - %s %s: a code word read as data, or called without CodeFn", n, what, own);
    } else {
        Log("CRASH %ld: %s window word 0x%08X", n, what, (unsigned)word);
    }
}
#endif

}  // namespace

#if defined(__APPLE__)
// macOS numbers its signals otherwise (SIGBUS is 10, 7 is SIGEMT; measured,
// docs/macos-round.md wave M0-c): the catcher names them by the system's own
// constants (crash_posix.cpp, its Darwin arm), as this file includes no
// system header.
const char* SignalName(std::uint32_t s);
#endif

#if defined(BOF3X_BASED)
// The own page (src/hook/bind.cpp, code words 10.1 and 10.6): the page after
// the token range, Bind_TableHi(), 16 bytes an entry; entries 0..15 the import
// slots' (0..13 used), 16..255 the functions of ours OwnToken gave a word.
constexpr std::uint32_t kOwnPageBytes = 0x1000, kOwnStride = 16, kOwnFirst = 16;

bool OwnPageWord(std::uint32_t word, char* out, size_t cap) {
    const std::uint32_t page = Bind_TableHi();
    if (!page || word - page >= kOwnPageBytes) return false;
    const unsigned entry = (word - page) / kOwnStride, into = (word - page) % kOwnStride;
    const void* fn = Bind_OwnEntry(entry);
    char where[260 + 16];
    if (fn) Where(reinterpret_cast<std::uintptr_t>(fn), where, sizeof where);
    const char* kind = entry < kOwnFirst ? "an import slot's" : "a function of ours";
    if (into)
        std::snprintf(out, cap, "the own page's word 0x%08X, entry %u +0x%X (inside an entry: no word names it; the "
                      "entry holds %s%s%s)",
                      (unsigned)word, entry, into, fn ? kind : "nothing", fn ? ", " : "", fn ? where : "");
    else if (fn)
        std::snprintf(out, cap, "the own page's word 0x%08X, entry %u, %s, %s", (unsigned)word, entry, kind, where);
    else
        std::snprintf(out, cap, "the own page's word 0x%08X, entry %u, empty (no word was given for it)",
                      (unsigned)word, entry);
    return true;
}

void ForcedFault(bool own) {
    if (own) {
        // The entries are written on the start-up thread; this one only reads
        // them, so the first function of ours to get a word is waited for (a
        // bound of 30 s, then the plain fault, said so).
        for (int tries = 0; tries < 3000; ++tries) {
            for (unsigned k = kOwnFirst; k < kOwnPageBytes / kOwnStride; ++k) {
                if (!Bind_OwnEntry(k)) continue;
                const std::uint32_t word = Bind_TableHi() + kOwnStride * k;
                Log("crash reporter: BOF3X_CRASH_TEST faulting now - a call of the own page's word 0x%08X (entry %u) "
                    "through the window, without CodeFn",
                    (unsigned)word, k);
                // window + word, the native place of the word, called as it
                // stands (the mistake CodeFn exists to prevent): the own page
                // is no access, so this faults
                const void* at = Wide(const void*, word);
                reinterpret_cast<void (*)()>(const_cast<void*>(at))();
                Fatal("crash reporter: a call of the own page's word 0x%08X returned (docs/based-image-code-words.md "
                      "10.1: the page is no access)",
                      (unsigned)word);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        Log("crash reporter: BOF3X_CRASH_TEST: no function of ours had an own-page word after 30 s; the plain fault");
    }
    Log("crash reporter: BOF3X_CRASH_TEST faulting now");
    volatile int* nowhere = BOF3_VALUE_IN_POINTER(reinterpret_cast<int*>(0x10));
    std::printf("%d\n", *nowhere);
}
#else
bool OwnPageWord(std::uint32_t, char*, size_t) { return false; }

void ForcedFault(bool own) {
    if (own) Log("crash reporter: BOF3X_CRASH_TEST: \":own\" is the based build's alone (no own page here); the plain fault");
    Log("crash reporter: BOF3X_CRASH_TEST faulting now");
    volatile int* nowhere = BOF3_VALUE_IN_POINTER(reinterpret_cast<int*>(0x10));
    std::printf("%d\n", *nowhere);
}
#endif

void SetRanges(std::uintptr_t engine_lo, std::uintptr_t engine_hi, std::uintptr_t image_lo, std::uintptr_t image_hi) {
    // Capcom's code range as this host maps it: BOF3.exe's .text, or the
    // stub page (host.h) - in bof3x.exe the no-access trap, where no return
    // address lies and an access is named as the trap (WriteReport).
    // CodeLo and CodeHi are VAs; these are the places.
#if defined(BOF3X_BASED)
    g_text_lo = reinterpret_cast<std::uintptr_t>(Wide(const void*, Img(CodeLo())));
    g_text_hi = reinterpret_cast<std::uintptr_t>(Wide(const void*, Img(CodeHi())));
#else
    g_text_lo = Img(CodeLo());
    g_text_hi = Img(CodeHi());
#endif
    g_engine_lo = engine_lo, g_engine_hi = engine_hi;
    g_image_lo = image_lo, g_image_hi = image_hi;
    std::snprintf(g_tag, sizeof g_tag, "  (%s)", EngineTag());
}

namespace {
// The stack's lines of a report: `kind` is the line's first word.
void StackLines(const char* kind, long n, std::uintptr_t sp) {
    char va[24];
    // Not a stack walk - the game's code has no frame pointers to follow and
    // the task stacks are hand-switched. Every word that looks like a return
    // address, nearest first; tools/crash_report.py names them. The words
    // are the width's: 4 bytes at 4-byte steps, or 8 at 8.
    int shown = 0;
    for (std::uint32_t off = 0; off < 0x2000 && shown < 40; off += sizeof(std::uintptr_t)) {
        std::uintptr_t v = 0;
        if (!Peek(sp + off, &v, sizeof v)) break;
        if (!AfterCall(v)) continue;
#if defined(BOF3X_BASED)
        // The engine is position-independent (the ELF) or loaded where the
        // system put it: a word in it with its module offset, "(bof3x+0x...)"
        // as the first line's, which tools/crash_report.py names by offset.
        if (v >= g_engine_lo && v < g_engine_hi) {
            char at[260 + 16];
            Where(v, at, sizeof at);
            Log("%s %ld: stack +0x%04lX  0x%016llX  (%s)", kind, n, (unsigned long)off, static_cast<unsigned long long>(v),
                at);
        } else {
            Log("%s %ld: stack +0x%04lX  0x%016llX%s", kind, n, (unsigned long)off, static_cast<unsigned long long>(v),
                VaOf(v, va, sizeof va));
        }
#else
        Log("%s %ld: stack +0x%04lX  0x%08lX%s%s", kind, n, (unsigned long)off, (unsigned long)v,
            v >= g_engine_lo && v < g_engine_hi ? g_tag : "", VaOf(v, va, sizeof va));
#endif
        ++shown;
    }
}

// operator new's, before it throws std::bad_alloc (or returns null, nothrow).
// A new-handler that returns is asked again for ever: it throws. Bounded: a
// place that goes on without the memory may ask at every frame.
void OnNoMemory() {
    static std::atomic<int> said{0};
    if (said.fetch_add(1) < 8) {
        char left[96] = "";
        MemoryText(left, sizeof left);
        Log("memory      the system refused an allocation%s%s", *left ? ": " : "", left);
    }
    throw std::bad_alloc();
}

// A C++ error nobody caught. The fault made on purpose brings the catcher's
// report, with the thrower's frames still on the stack below this one's.
[[noreturn]] void OnTerminate() {
    static std::atomic<bool> again{false};
    if (!again.exchange(true)) {
        const std::type_info* const type = abi::__cxa_current_exception_type();
        if (!type) {
            Log("CRASH: std::terminate, with no C++ error in flight");
        } else {
            int status = 0;
            char* const name = abi::__cxa_demangle(type->name(), nullptr, nullptr, &status);
            const char* const shown = name && status == 0 ? name : type->name();
            try {
                throw;
            } catch (const std::exception& e) {
                Log("CRASH: a C++ error nobody caught: %s: %s", shown, e.what());
            } catch (...) {
                Log("CRASH: a C++ error nobody caught: %s", shown);
            }
        }
        LogFlush();
#if defined(_WIN32)
        __builtin_trap();   // no SIGABRT reaches the Windows catcher
#endif
    }
    std::abort();
}
}  // namespace

bool InEngine(std::uintptr_t v) { return v >= g_engine_lo && v < g_engine_hi; }

void WatchCppErrors() {
    std::set_new_handler(OnNoMemory);
    std::set_terminate(OnTerminate);
}

void WriteThrow(const Fault& f) {
    Log("THROW %ld: a C++ error was thrown (exception 0x%08lX), thread %lu. If the log ends here, nothing caught it and it "
        "ended the game",
        f.number, (unsigned long)f.code, (unsigned long)f.thread);
    StackLines("THROW", f.number, f.sp);
}

void WriteReport(const Fault& f) {
    const long n = f.number;
    char where[260 + 16];   // MAX_PATH and a "+0x" offset
    const std::uintptr_t addr = f.addr;
    Where(addr, where, sizeof where);

    char va[24];
    if (f.is_signal) {
        Log("CRASH %ld: signal %u (%s, code %d) at 0x%0*llX%s (%s), thread %lu", n, (unsigned)f.code, SignalName(f.code),
            f.sub_code, static_cast<int>(2 * sizeof(std::uintptr_t)), static_cast<unsigned long long>(addr),
            VaOf(addr, va, sizeof va), where, (unsigned long)f.thread);
    } else {
#if defined(__x86_64__)
        Log("CRASH %ld: exception 0x%08lX at 0x%016llX%s (%s), thread %lu", n, (unsigned long)f.code,
            static_cast<unsigned long long>(addr), VaOf(addr, va, sizeof va), where, (unsigned long)f.thread);
#elif defined(__aarch64__)
        // not reached: the aarch64 catcher is crash_posix.cpp's, whose faults are signals
        Log("CRASH %ld: exception 0x%08lX at 0x%016llX%s (%s), thread %lu", n, (unsigned long)f.code,
            static_cast<unsigned long long>(addr), VaOf(addr, va, sizeof va), where, (unsigned long)f.thread);
#else
        Log("CRASH %ld: exception 0x%08lX at 0x%08X%s (%s), thread %lu", n, (unsigned long)f.code,
            (unsigned)addr, VaOf(addr, va, sizeof va), where, (unsigned long)f.thread);
#endif
    }
#if defined(BOF3X_BASED)
    // The window, named once: the report's addresses in it are window + word.
    Log("CRASH %ld: the window 0x%016llX..0x%016llX", n, static_cast<unsigned long long>(image::g_window),
        static_cast<unsigned long long>(image::g_window) + 0x100000000ull);
#endif
    if (f.access != Access::None) {
        const char* kind = f.access == Access::Read ? "reading" : f.access == Access::Write ? "writing"
                         : f.access == Access::Execute ? "executing" : nullptr;
#if defined(__x86_64__)
        if (kind)
            Log("CRASH %ld: %s 0x%016llX%s", n, kind, static_cast<unsigned long long>(f.access_at),
                VaOf(f.access_at, va, sizeof va));
        else if (f.is_signal)
            Log("CRASH %ld: an access at 0x%016llX, of a kind the CPU's trap %lu does not say", n,
                static_cast<unsigned long long>(f.access_at), (unsigned long)f.access_raw);
        else
            Log("CRASH %ld: access kind %lu at 0x%016llX", n, (unsigned long)f.access_raw,
                static_cast<unsigned long long>(f.access_at));
#elif defined(__aarch64__)
        // Other's raw is the exception syndrome (crash_aarch64.h AccessOf): 0 when the kernel gave none
        if (kind)
            Log("CRASH %ld: %s 0x%016llX%s", n, kind, static_cast<unsigned long long>(f.access_at),
                VaOf(f.access_at, va, sizeof va));
        else
            Log("CRASH %ld: an access at 0x%016llX, of a kind the exception syndrome 0x%016llX does not say", n,
                static_cast<unsigned long long>(f.access_at), static_cast<unsigned long long>(f.access_raw));
#else
        if (kind)
            Log("CRASH %ld: %s 0x%08lX%s", n, kind, (unsigned long)f.access_at, VaOf(f.access_at, va, sizeof va));
        else if (f.is_signal)
            Log("CRASH %ld: an access at 0x%08lX, of a kind the CPU's trap %lu does not say", n,
                (unsigned long)f.access_at, (unsigned long)f.access_raw);
        else
            Log("CRASH %ld: access kind %lu at 0x%08lX", n, (unsigned long)f.access_raw, (unsigned long)f.access_at);
#endif
        // The trap (docs/relocatable-image-design.md 4.5): in bof3x.exe .stub
        // is no-access, so a code value no function of ours stands for faults
        // there - named by its VA and the [[func]] it lies in.
        const std::uintptr_t at = f.access_at;
#if defined(BOF3X_BASED)
        // and every other word of the window by what lies there (above)
        if (InWindow(at)) NameWindowWord(n, f.access, WindowWord(at));
#else
        if (Bind_Active() && at >= g_text_lo && at < g_text_hi) {
            const std::uint32_t va32 = static_cast<std::uint32_t>(at) - ImageBase() + image::kBase;
            std::uint32_t start = 0;
            const char* fn = Bind_FuncName(va32, &start);
            Log("CRASH %ld: the trap - %s VA 0x%08X, %s+0x%X: a code value no function of ours stands for (the bind "
                "table, symbols.toml impl)",
                n, f.access == Access::Execute ? "a call or jump to" : "an access to", (unsigned)va32, fn ? fn : "no [[func]]",
                (unsigned)(va32 - start));
        }
#endif
    }
#if defined(__x86_64__)
    Log("CRASH %ld: rax %016llX rbx %016llX rcx %016llX rdx %016llX rsi %016llX rdi %016llX", n,
        static_cast<unsigned long long>(f.ax), static_cast<unsigned long long>(f.bx), static_cast<unsigned long long>(f.cx),
        static_cast<unsigned long long>(f.dx), static_cast<unsigned long long>(f.si), static_cast<unsigned long long>(f.di));
    Log("CRASH %ld: r8 %016llX r9 %016llX r10 %016llX r11 %016llX r12 %016llX r13 %016llX r14 %016llX r15 %016llX", n,
        static_cast<unsigned long long>(f.r8), static_cast<unsigned long long>(f.r9), static_cast<unsigned long long>(f.r10),
        static_cast<unsigned long long>(f.r11), static_cast<unsigned long long>(f.r12), static_cast<unsigned long long>(f.r13),
        static_cast<unsigned long long>(f.r14), static_cast<unsigned long long>(f.r15));
    Log("CRASH %ld: rbp %016llX rsp %016llX rip %016llX efl %08lX", n, static_cast<unsigned long long>(f.bp),
        static_cast<unsigned long long>(f.sp), static_cast<unsigned long long>(f.ip), (unsigned long)f.flags);
#elif defined(__aarch64__)
    // x0..x30 four to a line (x29 the frame pointer, x30 the link register),
    // then sp, pc, pstate, the fault address register and the syndrome
    for (int i = 0; i < 31; i += 4) {
        char regs[4 * 24 + 1];
        int k = 0;
        for (int j = i; j < i + 4 && j < 31; ++j)
            k += std::snprintf(regs + k, sizeof regs - static_cast<size_t>(k), "%sx%d %016llX", j == i ? "" : " ", j,
                               static_cast<unsigned long long>(f.a64.x[j]));
        Log("CRASH %ld: %s", n, regs);
    }
    Log("CRASH %ld: sp %016llX pc %016llX pstate %016llX far %016llX esr %016llX", n,
        static_cast<unsigned long long>(f.sp), static_cast<unsigned long long>(f.ip),
        static_cast<unsigned long long>(f.a64.pstate), static_cast<unsigned long long>(f.a64.fault_address),
        static_cast<unsigned long long>(f.a64.esr));
    // A leaf's return address, or a caller's before its prologue stored it,
    // is in x30 alone, never on the stack the scan below reads: named here as
    // a stack line is (tools/crash_report.py --log names "bof3x+0x...").
    {
        const std::uintptr_t lr = f.a64.x[30];
        char at[260 + 16];
        Where(lr, at, sizeof at);
        Log("CRASH %ld: lr 0x%016llX%s (%s)%s", n, static_cast<unsigned long long>(lr), VaOf(lr, va, sizeof va), at,
            AfterCall(lr) ? "" : " - not after a BL or BLR of our code");
    }
#else
    Log("CRASH %ld: eax %08lX ebx %08lX ecx %08lX edx %08lX esi %08lX edi %08lX", n, (unsigned long)f.ax,
        (unsigned long)f.bx, (unsigned long)f.cx, (unsigned long)f.dx, (unsigned long)f.si, (unsigned long)f.di);
    Log("CRASH %ld: ebp %08lX esp %08lX eip %08lX efl %08lX", n, (unsigned long)f.bp, (unsigned long)f.sp,
        (unsigned long)f.ip, (unsigned long)f.flags);
#endif

    std::uint8_t code[16];
    if (Peek(f.ip, code, sizeof code)) {
        char hex[3 * sizeof code + 1];
        for (size_t i = 0; i < sizeof code; ++i) std::snprintf(hex + 3 * i, 4, "%02X ", code[i]);
#if defined(__x86_64__)
        Log("CRASH %ld: bytes at rip: %s", n, hex);
#elif defined(__aarch64__)
        Log("CRASH %ld: bytes at pc: %s", n, hex);
#else
        Log("CRASH %ld: bytes at eip: %s", n, hex);
#endif
    }

    // Where the game was. Read through Peek: a crash may have taken these too.
    // Task_Records +0 / +2: task 0's state and frames left to sleep; +0x18 /
    // +0x1A: the top-level mode and step; MsgBoxState +8: the message index
    // (symbols.toml Task_Records, MsgBoxState).
    std::uint16_t area = 0, task0[2] = {0, 0}, mode_step[2] = {0, 0}, message = 0;
    Peek(reinterpret_cast<std::uintptr_t>(&Game_AreaNumber), &area, sizeof area);
#if defined(BOF3X_BASED)
    // the words widened into the window, where the image lies
    Peek(reinterpret_cast<std::uintptr_t>(Wide(const void*, Img(addr::Task_Records))), task0, sizeof task0);
    Peek(reinterpret_cast<std::uintptr_t>(Wide(const void*, Img(addr::Task_Records) + 0x18)), mode_step, sizeof mode_step);
    Peek(reinterpret_cast<std::uintptr_t>(Wide(const void*, Img(addr::MsgBoxState) + 8)), &message, sizeof message);
#else
    Peek(Img(addr::Task_Records), task0, sizeof task0);
    Peek(Img(addr::Task_Records) + 0x18, mode_step, sizeof mode_step);
    Peek(Img(addr::MsgBoxState) + 8, &message, sizeof message);
#endif
    Log("CRASH %ld: area 0x%04X, task 0 state %u sleep %u, mode %u step %u, message 0x%04X", n, area,
        task0[0], task0[1], mode_step[0], mode_step[1], message);

    StackLines("CRASH", n, f.sp);
}

void EndReport() {
    // The state hash's buffered frames, up to the one that faulted. On the
    // reporter's thread, while the faulting one waits; a fault inside the
    // hash's own fwrite would block here, and the catcher's 20 s bound still
    // lets the crash proceed.
    StateHash_Flush();
    LogFlush();
}

}  // namespace bof3::crash
