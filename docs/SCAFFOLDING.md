# Scaffolding — launcher, detour layer, generated symbol header

**Status:** STABLE (verified 2026-09-19 — phase 0 exit test passed, §5; §1, §2's shadow check and
§4's build re-checked against `CMakeLists.txt` / `CMakePresets.json` 2026-09-24; §4's preset list and CI jobs against
`CMakePresets.json` and `build.yml` 2026-12-04, after the wide-image round's stage D wave D2)

How our code gets into the game's process and takes over one original function
at a time. This is [`PLAN.md`](PLAN.md) phase 0. It is **scaffolding built to be
dismantled**: every function we land makes it matter less, and the endpoint of
the project is a build where none of it exists. Keep it thin.

The design is taken from two projects that finished this journey
([`prior-art/tr1x.md`](prior-art/tr1x.md) §2.1–2.4,
[`prior-art/openrct2.md`](prior-art/openrct2.md) §2.1). Both are GPL-3.0, so it
was implemented **from those notes' descriptions, not from their source**
(`CLAUDE.md` rule 5).

## 1. The pieces

| Piece | Where | What it does |
|---|---|---|
| `bof3x-launcher.exe` | `src/launcher/` | Hashes the player's `BOF3.exe` against the catalogued build, starts it **suspended**, runs `LoadLibraryW(bof3x.dll)` in it on a remote thread, waits for that to succeed, then resumes the game. Before that (since 2026-09-20) it shows a settings dialog, keeps its settings in `bof3x.ini` beside itself, hands ours to the game as environment variables and writes lines 1-2 of the game's `BOF3.CFG` ([`launcher-settings.md`](launcher-settings.md)). Since 2026-11-20 ([`launcher-portable.md`](launcher-portable.md) 14) `bof3x-launcher.exe` is the drawn launcher (`src/launcher/ui/`, Dear ImGui on SDL3, Windows and Linux) and the hosted start above is `bof3x-launcher-dev.exe`'s (`src/launcher/launcher.cpp`, no window), to which the player's launcher hands it. |
| `bof3x.dll` | `src/hook/` + `src/game/` | In `DllMain`: verify the image, then install every detour. Holds our reimplementations. |
| `bof3/symbols.gen.h` | generated into `build/gen/` | Every address, and the one binding of every callable name. Generated from [`symbols.toml`](../symbols.toml) by `tools/gen_symbols.py`; never committed, so it cannot drift. |

Because the process is suspended until the DLL has loaded, **every detour is in
place before the game's entry point `0x5BA057` runs.** There is no window in
which a game thread can be inside a function while we overwrite it.

The original file is never modified and never copied. The launcher works on
whatever install the player points it at (`--game <dir>`, else `BOF3_GAME_DIR`,
else the current directory, else `./bof3`).

### Two identity checks, on purpose

Every address in this project is only meaningful inside one exact image
(`CLAUDE.md` rule 3), so nothing is patched on faith:

- the **launcher** refuses to start a `BOF3.exe` whose SHA-256 is not
  `fixtures.toml`'s `pc-zh` build;
- the **DLL** independently refuses to patch unless the main module sits at
  `0x400000` with the PE timestamp and `SizeOfImage` recorded in
  `symbols.toml` `[meta]` — so it is also safe when loaded by something other
  than our launcher.

Both fail loudly (message box, log line, process ended). A half-patched game is
worse than no game.

## 2. The detour

Five bytes: `E9` + rel32, written over the first instruction(s) of the original
function. No trampoline, no disassembler, no MinHook. That is sound only
because of two commitments:

- `BOF3.exe` is `/FIXED` at `0x400000` with no `.reloc` ([`PLAN.md`](PLAN.md)
  §1) — a literal address is the function, every run.
- **A replaced function is replaced whole.** We never resume into the original
  body, so the prologue bytes the `jmp` destroys never execute again. This is
  `CLAUDE.md` rule 4 seen from the other side: no stubs, and no *wrappers*
  either. If you want to run code before or after an original function, you
  have not finished reading it yet.

### The A/B switch

`BOF3X_ORIGINAL` is an environment variable holding a comma-separated list of
function names, or `*`. For a listed function the patch is written in the
**other direction** — over the start of *our* function, jumping to Capcom's — so
every caller, including our own code, gets original behaviour in the same
process under the same loader.

```
BOF3X_ORIGINAL=File_Read   build/bof3x-launcher.exe     # that one is Capcom's
BOF3X_ORIGINAL=*           build/bof3x-launcher.exe     # all of it is Capcom's
```

This is what makes "did we change this, or break this?" a one-line experiment,
and it is the run configuration any replay-style regression oracle must use
([`prior-art/tr1x.md`](prior-art/tr1x.md) §3). `-falign-functions=16` exists for
this direction: none of our functions may be shorter than five bytes before the
next begins.

### The shadow check

The A/B switch compares two *runs*. `BOF3X_SHADOW=Name` compares the two
*functions*, in one process, on the same input — for a function whose effect no
external check can see. `bof3::CloneOriginal` (`hook/detour.h`) byte-copies the
original into executable memory before `Inject` destroys its entry; the owning
file then plans its own result on a copy of the state, lets the clone do the
real work, and compares — and, at start-up, can fuzz the pair on synthetic
input. First and so far only user: `Gfx_InvalidateTextures`
(`src/game/gfx_texcache.cpp`, [`asset-loading-path.md`](asset-loading-path.md)
§2). *Since then it is the usual check for a takeover: 81 `BOF3X_SHADOW`
names across 79 source files call `WantsShadow` (grep, 2026-09-24).*

It is **not a trampoline** and does not soften the rule that a replaced
function is replaced whole: nothing resumes into the original body, and a build
without the variable never makes the copy. It is sound only for a function
whose every relative jump and call stays inside the copied range — calls
through absolute slots or registers are fine — and that has to be established
from the disassembly, per function, and said where `CloneOriginal` is called.
A relative *call* that does leave can be named and re-aimed (`CloneCall`), at
the original callee or at another clone, so that cloned callers reach cloned
callees and never ours — `src/game/gfx_clut.cpp` clones three that way.
A `CloneCall` can also carry `expected`, the callee the disassembly showed:
the copy is refused if the site now reaches anything else, which catches a
call the tracer or a `RetargetCall` has already re-aimed (2026-09-22). A
"where the original called" site that lands on an entry an earlier module
has taken over is logged, not refused - that callee is checked against its
own copy and runs on both sides of the comparison.
`BOF3X_SHADOW` takes the names each file asks for (`Gfx_InvalidateTextures`,
`gfx_clut`) or `*`.
The copy exists in process memory only; nothing of Capcom's is written to disk.

**Self-tests without the game** (2026-09-22): with `BOF3X_SELFTEST_ONLY=1`
the DLL ends the process right after `InjectAll` - every inject done, every
start-up self-test run - before the game's main thread is ever resumed. No
window, no foreground grab, no dialog (neither `Fatal`'s nor the launcher's),
and the launcher does not write `BOF3.CFG`. It prints the game's pid and exits
with the game process's code: 0 when everything passed, 3 on a `Fatal`. About
half a second:

    BOF3X_SELFTEST_ONLY=1 BOF3X_SHADOW='*' build/bof3x-launcher.exe --game <dir> --no-config

**Two hosts since state 3** ([`state3-build.md`](state3-build.md)): the
launcher starts our own `bof3x.exe` by default and the hosted `BOF3.exe`
with `--host bof3` - or without `--host` when `BOF3X_SHADOW`,
`BOF3X_ORIGINAL`, `BOF3X_CALLTRACE` or `BOF3X_MP3=original` is set, since
`bof3x.exe` maps no code of Capcom's and refuses each; so the command above
still runs the hosted fuzz. The exe host's own self-test is the same command
without `BOF3X_SHADOW` (or with `--host exe`): the layout, the data copy,
the fourteen slot bindings, the x87 word, every inject and the check that
`.stub` holds nothing but the jmps. The build is green when both pass.

`BOF3X_EXEIMAGE=<cache>` (2026-10-10, [`exe-import-engine.md`](exe-import-engine.md) section 4.3)
runs before `InjectAll`: the cache's `base/exe/data.bin` is checked against
the running `.data` byte for byte, laid over it when the image came from the
PC's exe (a Fatal on any difference), only compared and logged when it came
from a disc; unset, nothing happens.

Because nothing is shared but the read-only `BOF3.exe`, several checkouts
(worktrees) can self-test at once, each logging to its own `build/bof3x.log`.
A self-test that *hangs* still hangs: kill it by the printed pid, never by
image name, which would end every other checkout's run too.

**A run that dies silently** - exit 127, no `Fatal`, no self-test lines -
is not a pass: `BOF3X_SHADOW='*'` did that once each for two agents in
round ten's wave three (2026-09-28, while a spell group was cloning under
a running game and several concurrent self-tests) and passed on the re-run
every time; not understood, never seen since
([`takeover-queue-round10.md`](takeover-queue-round10.md) §10). Read the
exit code, re-run on 127, and treat a third one as a bug to catch.

## 3. One name, bound once

For every function in `symbols.toml` that has a signature, the bare name is
bound **exactly once**, in the generated header, to one of two things:

| `symbols.toml` entry | The name `File_Open` is… |
|---|---|
| has `ret`/`params`, no `impl` | a macro: the literal address cast to a typed function pointer — calls Capcom's code |
| has `impl = "src/…"` | an ordinary prototype for **our** function |

Call sites are identical in both cases. So taking over a function touches none
of its callers:

1. Read it. Record what you learned in its `evidence` field — a signature in
   `symbols.toml` is a claim about the binary and the evidence rule applies.
2. Write it, whole, in the file of its translation unit under
   `src/game/<folder>/` ([`source-layout.md`](source-layout.md): its row in
   `analysis/tu_layout.tsv` names the file), as `extern "C"` with the
   recorded calling convention. Code of ours that is not Capcom's goes
   beside the unit it serves, in that folder; nothing new goes flat in
   `src/game/`, which holds the shared headers, the harness files and the
   runtime's file alone (CI: `tools/retire_shells.py --check --strict`).
3. Add `impl = "src/game/<folder>/<file>.cpp"` to its entry (CI:
   `tools/tu_census.py --check --strict`, every function in its unit's file).
4. Add `BOF3_INJECT(Name);` to that file's `<File>_Inject()` — **next to
   the code, not in a central table**, so the address and the implementation
   are reviewed in one diff. `src/hook/inject_all.cpp` only lists the files'
   `_Inject()` functions and the groups' self-tests, each self-test before
   the binds of the functions it compares.
5. If behaviour differs from the original *in any way a player or another
   function could observe*, it needs a [`DIVERGENCE.md`](DIVERGENCE.md) entry
   before it merges (rule 2). A faithful replacement needs none.

Data works the same way: `ctype` (and `count` for arrays) on a `[[data]]` entry
yields a typed lvalue or pointer macro at the literal address. When a block of
globals becomes ours the macro becomes a real variable, again with no call-site
churn — and note the class of cutover bug waiting there
([`prior-art/openrct2.md`](prior-art/openrct2.md) §3, aliased globals).

`tools/gen_symbols.py` rejects a name or an address bound twice, an address
outside the image, an `impl` without a signature, and an `impl` path that does
not exist.

### Hazard: our code runs on 16 KB coroutine stacks

Game logic does not run on the process's main stack. It runs inside one of four
cooperative tasks, each on a **0x4000-byte stack** carved out of a static arena
(`Task_Create` `0x5A9914`, [`attract-mode.md`](attract-mode.md) §2), switched by
a hand-written `esp` swap. Any function of ours that replaces game logic
inherits that stack, and there is no guard page below it — an overflow silently
corrupts the next task's stack or the data under the arena.

So: no large locals, no deep recursion, no `alloca`, and be suspicious of
library calls with big frames (`printf`-family formatting is the usual
offender; `hook/log.cpp` keeps its buffer at 1 KB for this reason). A function
that calls `Task_Sleep` is also *resumed* later with its stack intact — that
works for compiled C++ exactly as it does for Capcom's code, provided nothing
of ours holds a lock or an RAII guard across the yield.

### Not built yet, deliberately

- **Non-`__cdecl` conventions beyond what the compiler offers.** `cc` accepts
  `__stdcall`/`__fastcall`/`__thiscall`. MSVC6 functions that take arguments in
  arbitrary registers (whole-program-optimised leaves) will need a
  register-struct thunk as OpenRCT2 had; build it when the first one is met,
  against that real case.
- **The `*` flag** ("not ours, but our code already calls it") and a progress
  report. Both fall out of the generator once there is more than one module.
- **Pushing names back into Ghidra.** Phase 1.

## 4. Building

One toolchain, on purpose ([`prior-art/tr1x.md`](prior-art/tr1x.md) §2.8): the
way never to grow an MSVC dependency is never to have an MSVC path. **llvm-mingw,
i686 target**, C++20, no modules. 32-bit is not a preference — the DLL lives in
an i386 process until the last original instruction is gone
([`prior-art/openrct2.md`](prior-art/openrct2.md) §2.2).

```
cmake --preset i686
cmake --build build
build/bof3x-launcher.exe --game bof3              # the launcher's window, then the game
build/bof3x-launcher.exe --game bof3 --no-config  # straight to the game
```

The launcher shows its window before starting the game
([`launcher-settings.md`](launcher-settings.md); the drawn launcher since
2026-11-20, [`launcher-portable.md`](launcher-portable.md) 14); `--no-config`
skips it and shows no message box, which is what scripted and agent runs want.

Needs `i686-w64-mingw32-clang++`, `cmake` ≥ 3.25, `ninja` and `python` ≥ 3.11 on
`PATH` (or `LLVM_MINGW_ROOT` set), and, for the first configure, the network:
SDL3 is fetched at a pinned tag and built static into the DLL and, since
2026-09-24, the launcher too (`CMakeLists.txt`, the `bof3x_launcher` target;
[`THIRD_PARTY.md`](THIRD_PARTY.md) §2, DIV-0050), and since 2026-11-20 Dear
ImGui for the launcher's window ([`THIRD_PARTY.md`](THIRD_PARTY.md) §6); after
that `build/_deps` holds them. Verified with llvm-mingw 20260616 / clang
22.1.8, cmake 3.31.12, ninja 1.13.2. The build reads no game data; outputs land
in `build/`, which is gitignored. The DLL is linked `-static` so that it depends
only on system DLLs — it is loaded by path into a process whose search order we
do not control.

CI builds the same thing on every push to `main` and every pull request
(`.github/workflows/build.yml`): llvm-mingw at the tag above (its `ucrt`
flavour), cross-compiled on an Ubuntu runner, and it fails if either binary
imports anything but system DLLs - a `lib*.dll` from the toolchain or
`SDL3.dll` would mean the `-static` link broke. The two binaries are kept as a
workflow artifact for 14 days. `.github/workflows/checks.yml` runs
`tools/ledger_check.py` (the divergence ledger's shape and IDs, every
`DIV-NNNN` cited, `impl` lines against the detours, rule 4's markers) and
`gen_symbols.py`. No workflow reads game data or runs the game.

[`PLAN.md`](PLAN.md) phase 0 originally said "clang-cl and MSVC both green".
That was written before the TR1X note; this document supersedes it, and
`PLAN.md` has been updated.

Since the 64-bit build round ([`x64-build-round.md`](x64-build-round.md) 3
"XA4", 2026-11-01) the same toolchain has a second width: `cmake --preset
x86_64 && cmake --build build-x86_64` (`cmake/x86_64-llvm-mingw.cmake`, the
`x86_64-w64-mingw32-*` drivers beside the i686 ones) builds the exe host
alone - `bof3x.dll` without the fuzz files, `bof3x.exe` as a PE32+
(`tools/make_exe.py --width 64`) and the player's launcher - and nothing
that loads into `BOF3.exe`: the hosted mode, the shadow fuzz and
`bof3x-launcher-dev.exe` are the `i686` build's for ever (`CMakeLists.txt`,
`BOF3X_HOSTED_BUILD`). The `i686` build is unchanged by the switch
(`tools/codegen_same.py` against the build before it: `0 differ`). Since the
round's stage D (2026-11-07) CI runs the `x86_64` preset as a second job
that must pass like the `i686` one - the same link, import check and
artefact upload - and the release carries it as a second zip,
`bof3x-<tag>-win-x64.zip`. Until `v0.4.0-beta.4` that zip was the
developer's build and the `i686` zip, `bof3x-<tag>-win.zip`, the player's
default. Since the owner's call 2 of 2026-12-13 the 64-bit zip is the
players' default and the `i686` zip is `bof3x-<tag>-win-x86.zip`, for
compatibility and for developers
([`releases/README.md`](releases/README.md);
[`recomplauncher-round.md`](recomplauncher-round.md) "L1 as run").

**Since the wide-image round's stage D** ([`wide-image-stage-d.md`](wide-image-stage-d.md)
3b, WD1-w and WD1-l, 2026-12-04) **every 64-bit build is the based image**
([`based-image-design.md`](based-image-design.md)): the game's words are
places in a 4 GB window, reserved wherever the system gives it, and our code
lies outside it. The `x86_64`
preset sets `BOF3X_BASED`, links `bof3x.dll` high and writes the based
`bof3x.exe` (`tools/make_exe.py --width 64 --based`: PE32+, base
`0x140000000`, no relocations); a 64-bit Windows tree with `BOF3X_BASED` OFF
is refused at configure (`CMakeLists.txt:495-500`). `linux-x86_64` builds the
based ELF, linked PIE; OFF is refused there too
(`cmake/linux_target.cmake:75-78`). The narrow 64-bit builds (the image at
`0x400000` and every address the game sees below 4 GB,
[`x64-build-design.md`](x64-build-design.md)) and the `x86_64-based` and
`linux-x86_64-based` presets are gone (the owner's call 5).

**The presets as of 2026-12-30** (`CMakePresets.json`; every one builds
`RelWithDebInfo`):

| Preset | Build folder | What |
|---|---|---|
| `i686` | `build` | the player's Windows build, above |
| `x86_64` | `build-x86_64` | the 64-bit Windows exe host, above: the based image |
| `linux-x86_64` | `build-linux-x86_64` | the native Linux build, on Linux with the system's clang: the based ELF ([`linux-round.md`](linux-round.md); the release's tarball, [`releases/README.md`](releases/README.md) "The Linux tarball") |
| `linux-aarch64` | `build-linux-aarch64` | the same ELF for ARM64 ([`arm64-linux-round.md`](arm64-linux-round.md), A0-b): native on an ARM64 Linux machine (the Pi), or a cross build elsewhere with `BOF3X_LINUX_SYSROOT` set to a root `cmake/linux_sysroot.sh` made on the ARM64 machine (`cmake/aarch64-linux.cmake`). CI builds it natively and every release since `v0.3.0-beta.3` carries it |
| `macos-arm64` | `build-macos-arm64` | the native macOS build, on a Mac ([`macos-round.md`](macos-round.md)) |
| `android-arm64-v8a`, `android-x86_64` | see `android/build.sh` | the game's library for the Android app ([`android-round.md`](android-round.md)) |

`.github/workflows/build.yml` has six jobs: `i686`, `x86_64` (it checks
the based `bof3x.exe` with `make_exe.py --verify-only --based` and ends with
`tools/ast_cast_census.py` on `build-x86_64`), `linux-x86_64` (built, its
shape checked, and started to its first read of game data), `linux-aarch64`,
`macos` and `android`.
`.github/workflows/probes.yml` runs the platform probes by hand or
when they change ([`platform-probes.md`](platform-probes.md)). Read the
workflow files' header comments for the current shape; this section does not
follow every change.

Log: `build/bof3x.log`, next to the DLL, rewritten each run.

## 5. The exit test

> One function of Capcom's binary replaced by one function of ours, under a
> non-MSVC compiler, with the game still running. — `PLAN.md` phase 0

**Passed 2026-09-19.** Target: `File_Read` `0x5A7470`
([`asset-loading-path.md`](asset-loading-path.md) §1) — eleven instructions, five
callers, every one of them an asset loader, and its effect is checkable in
bytes.

| Run | Log | Result |
|---|---|---|
| default | `inject ON File_Read original 0x005A7470 -> ours`, then `first call File_Read(handle=0, size=1176679)` | **1,176,679 is the exact size of `DAT/FIRST.DAT`** — the game's first whole-file read was served by our function. Process alive with 5 threads 28 s later, memory growing (52.0 → 53.5 MB). |
| `BOF3X_ORIGINAL=File_Read` | `inject OFF File_Read ours -> original 0x005A7470`, no `first call` line | Same process shape, Capcom's code serving the reads. |

Compiled `File_Read` was checked by disassembly (`objdump -d build/bof3x.dll`):
it pushes `File_Slots[handle]`, `size`, `1`, `dst` and calls `0x5B9D4E`,
preserving `ebx`/`esi`/`edi`.

What the test did **not** establish: that the screen looked right. It was run
headlessly by an agent watching the log and the process list; nobody watched
the picture. Byte-for-byte that cannot matter for this function, but the first
replacement with a visible effect needs eyes.
