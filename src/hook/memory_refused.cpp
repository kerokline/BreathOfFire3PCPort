// See hook/memory_refused.h.
#include "hook/memory_refused.h"

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>

#include "hook/log.h"
#include "os/env.h"

namespace bof3::memory_refused {
namespace {

constexpr int kSites = 12;
struct Site {
    char name[16];
    unsigned at;   // the pass to refuse; 0: every one
    std::atomic<unsigned> passes{0};
};
struct Table {
    Site site[kSites];
    int n = 0;
    Table() {
        char text[160] = "";
        const std::uint32_t got = os::GetEnv("BOF3X_REFUSE", text, sizeof text);
        if (got == 0) return;
        if (got >= sizeof text) Fatal("BOF3X_REFUSE is longer than %u bytes", static_cast<unsigned>(sizeof text - 1));
        for (const char* p = text; *p;) {
            const std::size_t whole = std::strcspn(p, ","), name = std::strcspn(p, ",:");
            if (n == kSites || name == 0 || name >= sizeof site[0].name) Fatal("BOF3X_REFUSE=%s: not a list of site[:n]", text);
            std::memcpy(site[n].name, p, name);
            site[n].name[name] = '\0';
            site[n].at = p[name] == ':' ? static_cast<unsigned>(std::strtoul(p + name + 1, nullptr, 10)) : 0;
            ++n;
            p += whole;
            if (*p == ',') ++p;
        }
        Log("memory      BOF3X_REFUSE=%s: refusals made on purpose", text);
    }
};

}  // namespace

void Test(const char* name) {
    static Table table;
    for (int i = 0; i < table.n; ++i) {
        Site& s = table.site[i];
        if (std::strcmp(s.name, name) != 0) continue;
        const unsigned pass = s.passes.fetch_add(1) + 1;
        if (s.at == 0 || s.at == pass) throw std::bad_alloc();
    }
}

void Say(const char* what) {
    constexpr int kWhats = 16;
    constexpr unsigned kMost = 4;
    static std::atomic<const char*> whats[kWhats];
    static std::atomic<unsigned> times[kWhats];
    for (int i = 0; i < kWhats; ++i) {
        const char* held = nullptr;
        if (!whats[i].compare_exchange_strong(held, what) && held != what) continue;
        const unsigned time = times[i].fetch_add(1) + 1;
        if (time <= kMost) Log("memory      refused: %s%s", what, time == kMost ? " (not said again)" : "");
        return;
    }
}

}  // namespace bof3::memory_refused
