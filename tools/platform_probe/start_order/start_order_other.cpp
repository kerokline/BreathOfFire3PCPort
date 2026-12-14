// A second file of the program (start_order.cpp says what the probe asks): its
// C++ static and its constructor(101), to see how two files' initialisers of
// one image are ordered against each other.
#include <cstdio>

extern "C" void so_mark(const char* who, const char* what);

#ifdef SO_LIBRARY
#define SO_WHO "libgame"
#else
#define SO_WHO "start_static"
#endif

namespace {
struct Static {
    Static() { so_mark(SO_WHO, "C++ static of start_order_other.cpp"); }
} g_other;
}  // namespace

__attribute__((constructor(101))) static void OtherCtor101() { so_mark(SO_WHO, "constructor(101) of start_order_other.cpp"); }
