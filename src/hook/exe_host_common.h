// Portable exe-host startup steps shared by src/hook/exe_host.cpp (Windows)
// and src/hook/exe_host_posix.cpp (Linux / macOS / Android).
// Keeps the exe host's switch refusal, data loading, pointer rebase, FP
// control word check, post-inject / self-test / watcher sequence, and command
// line parsing in one place so the two hosts cannot drift.
#pragma once

namespace bof3 {

// True when environment variable `name` is set and not empty.
bool ExeHost_EnvSet(const char* name);

// BOF3X_RA_ACCOUNT: runs the sign-in flow and ends the process via `on_exit`
// when requested; no-op otherwise.
void ExeHost_CheckAchievementsAccount(void (*on_exit)(int));

// Step 7: stops with a Fatal if any hosted-only switch (common/hosted_switches.h)
// is set in the environment.
void ExeHost_RefuseHostedSwitches();

// Step 11: opens BOF3.exe when BOF3X_EXEFILE=1, maps .rdata, loads .data from
// BOF3X_EXEIMAGE or BOF3.exe, maps default keys, lays opt tables, logs mapped
// SHA-256, compares disc image with BOF3.exe if opened, and asserts .bss zero.
void ExeHost_CopyData();

// Step 12: checks every rebase.gen.h pointer word, moves data pointers by
// ImageBase() - kImageBase, and binds code words through Bind_Word.
void ExeHost_Rebase();

// Step 15: sets and checks the x87 control word + MXCSR on x86, or checks the
// default FPCR on ARM64.
void ExeHost_SetX87();

// Steps 18..22: state hash before/after InjectAll, StackWatch_Start,
// BOF3X_SELFTEST_ONLY (FpuGuard_SelfTest, ExeIcon_SelfTest,
// crt_rest::LogArenaHighMark, then `on_selftest_exit`), and watcher startups.
void ExeHost_RunAfterInjects(void* module, void (*on_selftest_exit)());

// Step 24: returns `line` advanced past the program name and following spaces,
// matching Capcom's _wincmdln.
char* ExeHost_PastProgramName(const char* line);

}  // namespace bof3
