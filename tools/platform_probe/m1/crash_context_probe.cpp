// The macOS runner's entry for tools/probes/crash_context_probe.cpp (docs/macos-round.md
// wave M1, unit M1-c: seams 3 and 8). The probe itself lives beside the other probes and is
// the Pi's too; this file is here so that the runner's M1 job, which builds what is in this
// folder, builds it. No game data. From the repository's root:
//
//   c++ -std=c++20 -O2 -ffp-contract=off -fsigned-char -Wall -I src \
//       tools/platform_probe/m1/crash_context_probe.cpp -o crash_context_probe && ./crash_context_probe
//
// It ends 0 with "crash_context_probe: all N checks passed", or 1 with the failures.
#include "../../probes/crash_context_probe.cpp"
