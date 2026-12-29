// Single source of truth for environment switches that require Capcom's code
// to be mapped in the process (hosted build only).
//
// Used by:
//   - src/hook/exe_host_common.cpp (ExeHost_RefuseHostedSwitches)
//   - src/launcher/launcher.cpp    (HostedOnlyAsked)
//   - src/launcher/ui/main.cpp     (HostedOnlyAsked)
//   - tools/ledger_switches.py     (scan_hosted_only)
#pragma once

#include <cstring>
#include <cwchar>

namespace bof3::hosted_switches {

// When `value` is null, any non-empty value triggers the switch; otherwise only
// an exact match against `value` triggers it (e.g. BOF3X_MP3=original).
struct Switch {
    const char* name;
    const wchar_t* wname;
    const char* value;
    const wchar_t* wvalue;
    const char* why;
};

inline constexpr Switch kSwitches[] = {
    {"BOF3X_ORIGINAL", L"BOF3X_ORIGINAL", nullptr, nullptr,
     "the A/B switch runs Capcom's code, which the exe host does not map"},
    {"BOF3X_SHADOW", L"BOF3X_SHADOW", nullptr, nullptr,
     "the shadow fuzz clones Capcom's code, which the exe host does not map"},
    {"BOF3X_MP3", L"BOF3X_MP3", "original", L"original",
     "Capcom's MP3 decoder is not mapped in the exe host (DIV-0091)"},
    {"BOF3X_MP3_COMPARE", L"BOF3X_MP3_COMPARE", nullptr, nullptr,
     "the comparison runs Capcom's MP3 decoder, which the exe host does not map (DIV-0091)"},
    {"BOF3X_CALLTRACE", L"BOF3X_CALLTRACE", nullptr, nullptr,
     "the call trace counts calls into Capcom's code, and the exe host maps none (.stub is the no-access trap)"},
};

namespace detail {

template <typename Char, typename GetEnvFn, typename FieldName, typename FieldValue, typename CmpFn>
inline const Switch* FindActiveImpl(GetEnvFn&& get_env, FieldName name_of, FieldValue val_of, CmpFn cmp) {
    for (const Switch& s : kSwitches) {
        const Char* const want = val_of(s);
        constexpr unsigned kCap = 32;
        Char buf[kCap] = {};
        // A length, or the room wanted when the value is longer than buf; 0 when
        // unset or empty, on every system. (Asked with no buffer, an empty value
        // answers 1.)
        const auto n = get_env(name_of(s), buf, kCap);
        if (n > 0 && (!want || (n < kCap && cmp(buf, want) == 0))) return &s;
    }
    return nullptr;
}

}  // namespace detail

// Narrow predicate: `get_env(const char* name, char* buf, unsigned cap)` follows
// GetEnvironmentVariableA / bof3::os::GetEnv's contract. Returns the first
// active hosted-only switch, or nullptr when none is set.
template <typename GetEnvFn>
inline const Switch* FindActive(GetEnvFn&& get_env) {
    return detail::FindActiveImpl<char>(
        get_env, [](const Switch& s) { return s.name; }, [](const Switch& s) { return s.value; }, std::strcmp);
}

// Wide predicate: `get_env_w(const wchar_t* name, wchar_t* buf, unsigned cap)`
// follows GetEnvironmentVariableW / bof3::os::GetEnvW's contract.
template <typename GetEnvWFn>
inline const Switch* FindActiveW(GetEnvWFn&& get_env_w) {
    return detail::FindActiveImpl<wchar_t>(
        get_env_w, [](const Switch& s) { return s.wname; }, [](const Switch& s) { return s.wvalue; }, std::wcscmp);
}

}  // namespace bof3::hosted_switches
