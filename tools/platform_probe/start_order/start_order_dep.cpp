// libdep.dylib (start_order.cpp says what the probe asks): a shared library
// the program and the game library link, standing for a shared SDL. It holds
// the line printer, and initialisers of its own.
#include <unistd.h>

#include <cstdio>
#include <cstring>

extern "C" __attribute__((visibility("default"))) void so_mark(const char* who, const char* what) {
    static int seq = 0;   // one counter per process: every image calls this one
    char line[256];
    const int n = std::snprintf(line, sizeof line, "%2d  %-13s %s\n", ++seq, who, what);
    if (n > 0) (void)!write(1, line, static_cast<size_t>(n));
}

namespace {
struct Static {
    Static() { so_mark("libdep", "C++ static"); }
} g_dep;
}  // namespace

__attribute__((constructor(101))) static void DepCtor101() { so_mark("libdep", "constructor(101)"); }
