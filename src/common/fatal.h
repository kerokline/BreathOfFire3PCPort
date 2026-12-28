// Log, tell the player, and end the process. Implemented in src/hook/log.cpp;
// declared here so common/ and headers included by hundreds of TUs do not pull
// in hook/log.h just for Fatal.
#pragma once

namespace bof3 {

// Log, tell the player, and end the process. For states we refuse to run in:
// continuing after a failed patch means running a game that is half ours and
// half not, without knowing which half (CLAUDE.md rule 4).
[[noreturn]] void Fatal(const char* fmt, ...) __attribute__((format(printf, 1, 2)));

}  // namespace bof3
