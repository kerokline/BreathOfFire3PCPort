// The run-time check of the start order (docs/macos-round.md seam 2; wave M1,
// unit M1-h): src/hook/exe_host_posix.cpp's FirstInitialiser, the same walk
// of the program's Mach header, in a program of two files. Built twice:
//
//   first_init_ab   first_init_probe.cpp linked first, first_init_other.cpp second
//   first_init_ba   the same two files the other way round
//
// first_init_ab must print "first initialiser is ours: yes" and first_init_ba
// "no": the walk finds what dyld runs first, and a link that puts another file
// first is seen. From the repository's root:
//   d=tools/platform_probe/m1
//   clang++ -std=c++20 -O1 $d/first_init_probe.cpp $d/first_init_other.cpp -o first_init_ab && ./first_init_ab
//   clang++ -std=c++20 -O1 $d/first_init_other.cpp $d/first_init_probe.cpp -o first_init_ba && ./first_init_ba
// Each line also names the initialiser section the walk read
// (__init_offsets or __mod_init_func) and the offsets from the header.
#include <mach-o/dyld.h>
#include <mach-o/ldsyms.h>
#include <mach-o/loader.h>

#include <cstdint>
#include <cstdio>

extern "C" int g_other_count;   // first_init_other.cpp's initialisers that ran so far

namespace {

const char* g_section = "none";
std::uintptr_t g_first = 0;
bool g_ran_first = false;
int g_seen_before = -1;
// exe_host_posix.cpp's FirstInitialiser, line for line (with the section's
// name kept for the print).
std::uintptr_t FirstInitialiser() {
    const mach_header_64* const mh = &_mh_execute_header;
    const std::uintptr_t header = reinterpret_cast<std::uintptr_t>(mh);
    const std::intptr_t slide = _dyld_get_image_vmaddr_slide(0);
    const auto* lc = reinterpret_cast<const load_command*>(mh + 1);
    for (std::uint32_t i = 0; i < mh->ncmds; ++i) {
        if (lc->cmd == LC_SEGMENT_64) {
            const auto* seg = reinterpret_cast<const segment_command_64*>(lc);
            const auto* sec = reinterpret_cast<const section_64*>(seg + 1);
            for (std::uint32_t s = 0; s < seg->nsects; ++s) {
                const std::uint32_t type = sec[s].flags & SECTION_TYPE;
                if (sec[s].size == 0 || (type != S_INIT_FUNC_OFFSETS && type != S_MOD_INIT_FUNC_POINTERS)) continue;
                const std::uintptr_t at = static_cast<std::uintptr_t>(sec[s].addr + slide);
                g_section = type == S_INIT_FUNC_OFFSETS ? "__init_offsets" : "__mod_init_func";
                if (type == S_INIT_FUNC_OFFSETS) return header + *reinterpret_cast<const std::uint32_t*>(at);
                return *reinterpret_cast<const std::uintptr_t*>(at);
            }
        }
        lc = reinterpret_cast<const load_command*>(reinterpret_cast<const char*>(lc) + lc->cmdsize);
    }
    return 0;
}

struct Static {
    Static() { std::printf("  first_init_probe.cpp: its C++ static\n"); }
} g_static;

}  // namespace

__attribute__((constructor(101), used)) static void ProbeFirst() {
    g_seen_before = g_other_count;
    g_first = FirstInitialiser();
    g_ran_first = g_first == reinterpret_cast<std::uintptr_t>(&ProbeFirst);
    std::printf("  first_init_probe.cpp: constructor(101), after %d initialiser(s) of the other file\n", g_seen_before);
}

int main() {
    const std::uintptr_t header = reinterpret_cast<std::uintptr_t>(&_mh_execute_header);
    std::printf("first initialiser is ours: %s (section %s, first at header + 0x%llx, ours at header + 0x%llx; the "
                "other file's initialisers before ours: %d)\n",
                g_ran_first ? "yes" : "no", g_section, static_cast<unsigned long long>(g_first - header),
                static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(&ProbeFirst) - header), g_seen_before);
    std::printf("the walk %s what ran\n",
                g_ran_first == (g_seen_before == 0) ? "agrees with" : "DOES NOT agree with");
    return 0;
}
