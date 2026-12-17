// The second file of first_init_probe.cpp's program: a constructor(101) and
// a C++ static, each counted as it runs, so the probe can tell whether any of
// them ran before its own first initialiser.
#include <cstdio>

extern "C" int g_other_count = 0;

namespace {
struct Static {
    Static() {
        ++g_other_count;
        std::printf("  first_init_other.cpp: its C++ static\n");
    }
} g_other;
}  // namespace

__attribute__((constructor(101))) static void OtherFirst() {
    ++g_other_count;
    std::printf("  first_init_other.cpp: constructor(101)\n");
}
