// bof3::os, the process, on Windows: SetEnvironmentVariable and CreateProcessW.
// See os/process.h.

#include "os/process.h"

#include <windows.h>

#include <cstdio>
#include <cwctype>

namespace bof3::os {

bool SetEnv(const char* name, const char* value) noexcept { return SetEnvironmentVariableA(name, value) != 0; }
bool SetEnvW(const wchar_t* name, const wchar_t* value) noexcept { return SetEnvironmentVariableW(name, value) != 0; }

namespace {

// The name of a block entry "NAME=value" (an entry that starts with '=' - the
// drive's folders, "=C:=C:\..." - keeps its first '=' in the name).
std::wstring EntryName(const std::wstring& e) {
    const std::size_t eq = e.find(L'=', 1);
    return eq == std::wstring::npos ? e : e.substr(0, eq);
}

bool SameVar(const std::wstring& a, const std::wstring& b) {   // Windows' names: case does not count
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (std::towupper(a[i]) != std::towupper(b[i])) return false;
    return true;
}

// This process's environment with `add` over it, as a block for
// CREATE_UNICODE_ENVIRONMENT: entries ended by a 0, the block by one more.
bool EnvBlock(const std::vector<std::pair<std::wstring, std::wstring>>& add, std::vector<wchar_t>& block) {
    std::vector<std::wstring> entries;
    if (wchar_t* env = GetEnvironmentStringsW()) {
        for (const wchar_t* p = env; *p; p += std::wcslen(p) + 1) entries.emplace_back(p);
        FreeEnvironmentStringsW(env);
    } else {
        return false;
    }
    for (const auto& [name, value] : add) {
        for (std::size_t i = 0; i < entries.size();)
            if (SameVar(EntryName(entries[i]), name)) entries.erase(entries.begin() + static_cast<std::ptrdiff_t>(i));
            else ++i;
        if (!value.empty()) entries.push_back(name + L"=" + value);
    }
    block.clear();
    for (const std::wstring& e : entries) {
        block.insert(block.end(), e.begin(), e.end());
        block.push_back(L'\0');
    }
    if (entries.empty()) block.push_back(L'\0');
    block.push_back(L'\0');
    return true;
}

// One argument of the command line, in double quotes, by the C runtime's
// rules (the way CommandLineToArgvW and the CRT read it back): a run of
// backslashes is literal unless a double quote follows it, so a run before
// the closing quote - a folder "D:\" - is doubled, and a double quote inside
// is escaped. An argument with neither is the same text it always was.
std::wstring Quoted(const std::wstring& arg) {
    std::wstring out = L"\"";
    std::size_t slashes = 0;
    for (const wchar_t c : arg) {
        if (c == L'\\') {
            ++slashes;
            continue;
        }
        out.append(c == L'"' ? slashes * 2 + 1 : slashes, L'\\');
        out += c;
        slashes = 0;
    }
    out.append(slashes * 2, L'\\');
    out += L'"';
    return out;
}

}  // namespace

bool ChildStart(const ChildSpec& spec, Child* child, std::uint32_t* error) noexcept {
    try {
        *child = Child{};
        std::wstring line = L"\"" + spec.program + L"\"";
        for (const std::wstring& a : spec.args) line += L" " + Quoted(a);
        std::vector<wchar_t> block;
        if (!spec.env.empty() && !EnvBlock(spec.env, block)) {
            if (error) *error = GetLastError();
            return false;
        }
        STARTUPINFOW si{};
        si.cb = sizeof si;
        HANDLE rd = nullptr, wr = nullptr, nul = INVALID_HANDLE_VALUE, in_rd = nullptr, in_wr = nullptr;
        const bool input = spec.capture && !spec.input.empty();
        if (spec.input.size() > 4096) {
            if (error) *error = ERROR_INVALID_PARAMETER;
            return false;
        }
        if (spec.capture) {
            SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
            if (!CreatePipe(&rd, &wr, &sa, 0)) {
                if (error) *error = GetLastError();
                return false;
            }
            SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
            if (input) {
                // The child's stdin: the read end inherited, the write end ours alone.
                if (!CreatePipe(&in_rd, &in_wr, &sa, 4096)) {
                    if (error) *error = GetLastError();
                    CloseHandle(rd);
                    CloseHandle(wr);
                    return false;
                }
                SetHandleInformation(in_wr, HANDLE_FLAG_INHERIT, 0);
            } else {
                nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
            }
            si.dwFlags = STARTF_USESTDHANDLES;
            si.hStdInput = input ? in_rd : nul;
            si.hStdOutput = wr;
            si.hStdError = wr;
        }
        // own_output: the child writes to this process's own file or pipe
        // (the hand-over to the developer launcher, as launcher.cpp's
        // ForwardToDevLauncher made it before stage P6).
        const bool own = !spec.capture && spec.own_output && OutputRedirected();
        if (own) {
            si.dwFlags = STARTF_USESTDHANDLES;
            si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
            si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
            si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
        }
        DWORD flags = 0;
        if (spec.suspended) flags |= CREATE_SUSPENDED;
        if (spec.no_window) flags |= CREATE_NO_WINDOW;
        if (!block.empty()) flags |= CREATE_UNICODE_ENVIRONMENT;
        PROCESS_INFORMATION pi{};
        const BOOL ok = CreateProcessW(spec.program.c_str(), line.data(), nullptr, nullptr, spec.capture || own ? TRUE : FALSE,
                                       flags, block.empty() ? nullptr : block.data(),
                                       spec.directory.empty() ? nullptr : spec.directory.c_str(), &si, &pi);
        const DWORD why = ok ? 0 : GetLastError();
        if (wr) CloseHandle(wr);
        if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
        if (in_rd) CloseHandle(in_rd);
        if (in_wr) {
            // The pipe holds 4096 bytes, so this does not wait for the child.
            DWORD wrote = 0;
            if (ok) WriteFile(in_wr, spec.input.data(), static_cast<DWORD>(spec.input.size()), &wrote, nullptr);
            CloseHandle(in_wr);
        }
        if (!ok) {
            if (rd) CloseHandle(rd);
            if (error) *error = why;
            return false;
        }
        child->process = reinterpret_cast<std::intptr_t>(pi.hProcess);
        child->thread = reinterpret_cast<std::intptr_t>(pi.hThread);
        child->out = rd ? reinterpret_cast<std::intptr_t>(rd) : -1;
        child->pid = pi.dwProcessId;
        return true;
    } catch (...) {
        if (error) *error = ERROR_NOT_ENOUGH_MEMORY;
        return false;
    }
}

bool ChildResume(Child& child) noexcept {
    return child.thread != -1 && ResumeThread(reinterpret_cast<HANDLE>(child.thread)) != static_cast<DWORD>(-1);
}

std::int64_t ChildRead(Child& child, void* to, std::size_t n) noexcept {
    if (child.out == -1) return -1;
    DWORD got = 0;
    const DWORD want = n > 0x7FFFFFFF ? 0x7FFFFFFF : static_cast<DWORD>(n);
    if (!ReadFile(reinterpret_cast<HANDLE>(child.out), to, want, &got, nullptr))
        return GetLastError() == ERROR_BROKEN_PIPE ? 0 : -1;   // the child's end closed
    return got;
}

bool ChildWait(Child& child, std::uint32_t* code) noexcept {
    if (child.process == -1) return false;
    const HANDLE p = reinterpret_cast<HANDLE>(child.process);
    if (WaitForSingleObject(p, INFINITE) != WAIT_OBJECT_0) return false;
    DWORD c = 1;
    if (!GetExitCodeProcess(p, &c)) return false;
    if (code) *code = c;
    return true;
}

bool ChildEnd(Child& child, std::uint32_t code) noexcept {
    return child.process != -1 && TerminateProcess(reinterpret_cast<HANDLE>(child.process), code);
}

void ChildClose(Child& child) noexcept {
    for (std::intptr_t* h : {&child.out, &child.thread, &child.process})
        if (*h != -1) {
            CloseHandle(reinterpret_cast<HANDLE>(*h));
            *h = -1;
        }
}

bool OutputRedirected() noexcept {
    // launcher.cpp's test before stage P6 (ForwardToDevLauncher): a harness's pipe or a file, not a console
    const auto redirected = [](DWORD which) {
        const HANDLE h = GetStdHandle(which);
        if (!h || h == INVALID_HANDLE_VALUE) return false;
        const DWORD type = GetFileType(h);
        return type == FILE_TYPE_PIPE || type == FILE_TYPE_DISK;
    };
    return redirected(STD_OUTPUT_HANDLE) && redirected(STD_ERROR_HANDLE);
}

void AttachParentTerminal() noexcept {
    // launcher.cpp's AttachParentConsole before stage P6, unchanged
    const auto held = [](DWORD which) {
        const HANDLE h = GetStdHandle(which);
        return h != nullptr && h != INVALID_HANDLE_VALUE && GetFileType(h) != FILE_TYPE_UNKNOWN;
    };
    const bool out = held(STD_OUTPUT_HANDLE), err = held(STD_ERROR_HANDLE);
    if (out && err) return;
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) return;   // double-clicked: no terminal to write to
    if (!out) std::freopen("CONOUT$", "w", stdout);
    if (!err) std::freopen("CONOUT$", "w", stderr);
}

}  // namespace bof3::os
