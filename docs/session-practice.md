# Session practice: methods and traps for working sessions

**Status:** STABLE (2026-12-11: moved here from the session notes Claude Code kept outside the repo; every tool,
switch and file named below was checked to exist in the tree on that date, except where a line says otherwise).

How the work on this repo is run - by agents and by humans - and the traps that cost time once. It is the
companion to [`HANDOFF.md`](HANDOFF.md)'s [traps section](HANDOFF.md#traps-already-paid-for): where a trap is
already written there or in another doc, this doc points to it and adds only what that line does not say.
Dates are when a thing was found. **The owner's own calls are marked "the owner, <date>"**; everything else is a
finding.

1. [Parallel rounds: the method](#1-parallel-rounds-the-method)
2. [Worktrees and concurrent sessions](#2-worktrees-and-concurrent-sessions)
3. [Merging a round](#3-merging-a-round)
4. [Gates before a PR](#4-gates-before-a-pr)
5. [Lessons by round](#5-lessons-by-round)
6. [Cleaning up branches after the DCO rewrite](#6-cleaning-up-branches-after-the-dco-rewrite)
7. [Run chains](#7-run-chains)
8. [Proof runs and self-tests](#8-proof-runs-and-self-tests)
9. [Captures](#9-captures)
10. [Recipes and routes](#10-recipes-and-routes)
11. [Shell and editing traps](#11-shell-and-editing-traps)
12. [Engine and data traps](#12-engine-and-data-traps)

## 1. Parallel rounds: the method

Takeover work runs as parallel groups: one agent per group of functions, each in its own worktree and its own new
source file, headless self-tests only (`BOF3X_SELFTEST_ONLY=1`), then merged one branch at a time and validated by
a single batched live check. The owner asked for this on 2026-09-22; the owner chose Opus 5.5 for the subagents on
2026-09-24 (ten groups, 209 functions, all merged).

Why: the live check needs the owner's machine hands-off for over an hour, so it is the bottleneck; everything
before it can run at the same time.

The owner's calls on how rounds run:

- **One round at a time** (the owner, 2026-10-17: "one at a time" - one round's merges and live checks at a time).
  The exception the owner allowed on 2026-10-19: a second round may run beside it when it adds no functionality
  (investigation, naming).
- Stage a round as a doc first; launch only at the owner's word; push and open the PR only at the owner's word.
- **Waves of about 350 functions fit one 5-hour usage window; 465 did not** (round nine, 2026-09-25..26, the
  spell round; the owner asked to split into smaller waves).
- The owner asked for an Opus re-verification of a stage a Haiku coordinator ran, and it found real gaps; the
  owner also asked for cheaper subagents for read-only passes (2026-11-09).
- For the wide-image stage B waves 4 and 5 (2026-12-02), a round the docs gave to the Linux laptop ran whole on
  the Windows desktop. The owner's word: do it here if possible, else a draft PR for the laptop.
- The owner approved follow-up units inside a wave (the x87 round's X2, 2026-12-05: edge seeds for wrong versions
  no group caught, helpers moved into the shared header) once all units had merged; the brief was
  `analysis/x87_round_x2f_brief.md`.

Findings about running a round:

- A decided "to build" list in [`owner-review.md`](owner-review.md) can drop silently when later rounds start:
  check it against the PRs.
- Keep briefs in `analysis/` (round nine's were `analysis/round9_*brief.md`) so a new session can launch the next
  wave; point the brief's `reset --hard` at the branch tip first.
- The shape that worked (wide-image stage B, waves 4 and 5): a round branch and one worktree per unit under a
  harness root (`D:\bof3x-runs\<round>` on the desktop), one shared brief in the main checkout's `analysis/` plus a
  short per-unit prompt, a base i686 build every unit compares against with `tools/codegen_same.py`, a `game.lock`
  directory for game runs (`mkdir <root>/game.lock`; game runs go one at a time on the machine), each unit's "as
  run" text in its scratch, a docs agent at the end.
- When a unit hands back first, send its cross-unit findings to the unit still running and have that unit merge
  the finished branch; the last unit merging the round branch itself makes the final merge trivial and its tested
  tree the tip's.
- Only a hand-back report means merge.
- **Always build before calling a stage done** (2026-10-19: header-only and Python-only checks missed that the tree
  no longer built).
- Subagents may not write REPORT.md files: their hand-back message is the report; save the proposed doc text
  yourself.
- **A usage cap cuts every agent at once** - see the HANDOFF trap of that name. Nothing is lost: the worktrees keep
  the files. Resume each with SendMessage ("commit your WIP first, then finish"); they pick up with context. Do not
  restart them.
- The session scratchpad is shared between agents: tell each agent to use a per-group subdirectory.
- Agents must not edit a shared harness mid-wave (eleven parallel edits cost a consolidation group in round nine);
  gaps go in their own fuzz files and a coordinator fix after the wave.
- Tell agents that a cheat or a divergence may patch bytes inside a function they take (DIV-0046 was lost once;
  DIV-0041 was kept by reading the patch back).
- **Agents number nothing** in the ledger or in [`known-defects.md`](known-defects.md) (D-numbers collide); they
  describe, and the coordinator numbers after the merges. See also the HANDOFF trap "One DIV number a group does
  not use shifts every later group's".
- Tell every agent to pass `--no-config` to `bof3x-launcher.exe`: without it the player's launcher window opens on
  the owner's screen (it happened once, 2026-12-02).
- A recipe A/B while the owner is away is a frame or state hash, not screen grabs (the display sleeps).
- The coordinator's live runs used to kill every `BOF3.exe` by image name and cut the agents' self-tests short; the
  runners are PID-specific now. Batch scripts run detached (`nohup bash script &` in a subshell), since the Bash
  tool's 10-minute ceiling ends long batches. Two runners sharing one harness root still kill each other's games:
  see the HANDOFF trap "Two agents can run games at once only from separate harness roots".
- After a round merges, remove its worktrees and branches (classify them as in
  [section 6](#6-cleaning-up-branches-after-the-dco-rewrite)).

## 2. Worktrees and concurrent sessions

- **Agent worktrees start from `main`, not the working branch**: see the HANDOFF trap of that name. Tell every
  agent to `git reset --hard <sha>` onto the branch tip first.
- **Other sessions share the main checkout.** On 2026-09-22 a review session found the main checkout mid-merge
  (`MERGE_HEAD` present, `UU` files) because another session was merging round 3's groups into
  `phase-3/further-mining-attract` at the same time. The owner runs takeover rounds and reviews in parallel
  sessions against the one checkout. Editing the main tree during someone else's open merge corrupts their conflict
  resolution, and a script that stops at its first check can still look as if it wrote.
  Before any edit in the main checkout, run `git status --short` and look for `.git/MERGE_HEAD`. If another session
  is active, branch a worktree under `.claude/worktrees/` from the reviewed commit; build and self-test there
  (`BOF3X_SELFTEST_ONLY=1 BOF3X_SHADOW='*'`, `--game` pointing at the main checkout's `bof3/`); commit; and merge
  into the branch only when the owner says the other work has landed and the tree is clean.
- **Merge a round in a scratch worktree, never the main checkout**: `--no-ff`, one branch at a time, into a local
  round branch; build and self-test after each.
- **Never build a merge in the tree the running units compare against** (the x87 round, wave X2, 2026-12-05): the
  coordinator built the first merge in `x87\round\build`, the units' `codegen_same` base, and had to restore it and
  warn the units. Keep the base tree detached at the wave's base, and do merges in a second worktree of the round
  branch (`x87\rtip`).
- **`analysis/` is gitignored, so worktrees lack it:** `statehash.py check` must point at the main checkout's
  `analysis/statehash`; `exe_own.py measure` needs `--analysis <main checkout>/analysis`. In round eight
  (2026-09-25, 22 groups, 440 functions) agents appended their `entries_logic.txt` lines to the main checkout's file
  and the coordinator ran `analysis/consolidate_entries.py` before the hash. That script is in the main checkout's
  gitignored `analysis/` (present on the desktop 2026-12-11), not in the tree. It also wraps comments: the tracer
  reads 511 characters a line, and a longer agent comment stopped a hash run. Agents' scripts can clobber the
  shared file: see the HANDOFF trap "Parallel agents share `analysis/calltrace/entries_logic.txt`".
- WSL fetches must come from the main checkout's path (`file:///mnt/c/.../BreathOfFire3PCPort`), not a worktree's:
  a worktree's `.git` file names a Windows path.

## 3. Merging a round

- **The conflicts are "both sides appended"** in `symbols.toml`, `CMakeLists.txt` and `inject_all.cpp`: keep both,
  then make sure the CMake source list's `)` is only on the last line (a merge left one mid-list once). Verify with
  `gen_symbols.py`, a build, and a `'*'` self-test after each merge. A keep-both on `symbols.toml` must repeat the
  shared `[[func]]` header when a hunk starts mid-entry. For when git splices one group's block onto another's, see
  the HANDOFF trap "`symbols.toml` does not merge by text".
- Two groups naming one table give a duplicate `[[data]]` pc: drop it by exact entry, never by block.
- `DrawPool_Grow` must stay the last inject line; a keep-both merge can double it.
- **Defect numbers collide with `main` while a round runs** (the round's D444 and PR #329's D444, 2026-12-05): at
  each merge of `main`, check the round's D-numbers against `main`'s and renumber the round's (docs and source
  comments; same-length edits keep the line count).
- **`main` gets merged into the round several times a day when other sessions land PRs**, and another machine may
  push the same merge to the round branch first: fetch before merging. After each merge regenerate `width_census`,
  `typed_left`, `data_census` and `x87_blocks`, and run PR #329's `frame_census.py build --check` (it needs an i686
  build).
- At each merge (x87 wave X3): `inject_all.cpp` conflicts where units add a fuzz declaration (keep all); new fuzz
  files need `typed_left.tsv` rows (run `typed_left.py`, give the `-` rows the harness reason); removed renamed
  helpers need `#gone` lines in `analysis/tu_renames.tsv`; `x87_blocks.py` needs `width_census.py` regenerated
  first.
- `codegen_same.py <unit>/build <rtip>/build` shows that a unit's objects in the merged build are its tested ones,
  which stands in for rerunning its groups after each merge.
- **Units that each edit their own rows of one committed row list conflict at every merge**
  (`analysis/arm64_standings.tsv`, `analysis/linux_tree_aarch64.tsv`; the ARM64 round, 2026-12-06). A three-way
  merge by row settles it: ours, minus the rows theirs removed, plus the rows theirs added. The script used,
  `rowmerge.py`, reads the index stages of the conflicted files; it sits in that round's coordinator scratch, not in
  the tree. The list's own `--check` is the judge afterwards.
- At each merge (ARM64 round) regenerate `width_census.py`, `reloc_census.py` and `reloc_bare.py` (run with no flag)
  before their `--check`; new asm arms raise `reloc_census`'s `asm_operand` gate on purpose: say so in the merge
  message.
- **Rerun the width census after every source removal, the coordinator's own commits included**: an orphan
  `based_verdicts.tsv` row failed CI on PR 320 after a late `crash_posix.cpp` edit (2026-12-04).

## 4. Gates before a PR

- **A round's self-test line** is the hosted `BOF3X_SHADOW='*'` run plus the exe-host run and the moved-base run
  (`BOF3X_IMAGEBASE=0xA00000 --host exe`, which needs `bof3x-A00000.exe` copied into `L/`). `BOF3X_SHADOW='*'` is a
  Fatal on `--host exe`: there the suite is `BOF3X_SELFTEST_ONLY=1` alone. The commands are in HANDOFF's
  [How to run things](HANDOFF.md#how-to-run-things) (the self-tests line). The hosted `'*'` run's length and the
  "count its log lines a minute apart" rule are HANDOFF's 64-bit round trap; `BOF3X_LANG=original` in the main
  checkout is HANDOFF's "`BOF3X_SHADOW='*'` in the main checkout's `build/` fails under the owner's settings";
  `attract_run.py`'s `--lang` is HANDOFF's trap of that name; the dev launcher for `BOF3X_ORIGINAL` /
  `BOF3X_SHADOW` runs is HANDOFF's "Never run anything unattended that can show a dialog".
- **CI checks a round's gate misses:** `data_census --strict` (`typed_left.tsv` rows for changed raw sites) and
  `reloc_census --check` (a deliberate rise needs the census regenerated and said in the commit). Run both, and
  `ledger_check.py`, before a PR.
- **Before a PR, run every `python tools/...` step of `.github/workflows/checks.yml`, not a chosen few** (PR 315,
  2026-12-02: `data_census --check`, `os_census --check / --boundary / --headers` and `retire_shells --check
  --strict` failed in CI; the round had run `data_census --strict` only). Pull the list with a grep of the workflow
  and loop over it; `gen_symbols.py`'s step needs `RUNNER_TEMP`.
- `tools/cpp_items.py` matches braces without the preprocessor: a brace opened once in each branch of an `#if`
  breaks it (give both branches one brace behind a macro).
- **The Linux CI job's last steps are gates too** (PR 315): `tools/linux_probe/linux_tree.py --check --jobs N`
  (every `.cpp` compiled for narrow Linux: a file of the Windows build alone goes in its `WINDOWS_ONLY`
  list) and `tools/fnptr_census.py --build build-linux-x86_64 --check`. Both run in the WSL in about two minutes
  each on the desktop (clone under the WSL home's `~/src`, fetch from `file:///mnt/c/.../BreathOfFire3PCPort`, not
  from a worktree path). Tell a unit that adds a source file to run the tree check.
- **A wave's local gate must also run the two shrink-only lists CI runs outside `checks.yml`** (x87 wave X4,
  2026-12-06): `python tools/ast_cast_census.py build-x86_64 --check` (the x86_64 job) and the Linux job's census
  step (`tools/fnptr_census.py`'s `WAITING`). Both failed in CI after a unit put code behind
  `#if defined(__i386__)`; the fix each time was removing the rows CI named.
- **A unit that changes `src/os` runs the seam's host tests** (PR 315): `cmake -S tools/os_host -B <dir> -G Ninja
  -DCMAKE_CXX_COMPILER=<arch>-w64-mingw32-clang++ -DCMAKE_EXE_LINKER_FLAGS=-static`, then `os_tests.exe` under
  `timeout`, at both widths (seconds each). WB5c made `RunOnPlacedStack` run on x86-64 Windows without them; the
  test's nested call looped for ever and the CI job hung 25 minutes until the owner noticed. **A CI step on this
  repo that runs for minutes past `main`'s time is a hang, not a slow runner.**
- **`-fsyntax-only` does not run the assembler.** For "does this compile on ARM64" use `-c` (or the Pi's
  `linux_tree.py --codegen`); two units found x87 asm passing `-fsyntax-only` on aarch64 (2026-12-06).
- Reading a CI job's log while the run is still in progress:
  `gh api --allow-escape-sequences repos/<owner>/<repo>/actions/jobs/<job id>/logs`.
- A `gh pr edit --body-file` after a failed Write sends the old file: write a new file name, or check the Write
  result first.

## 5. Lessons by round

What a round taught that is not already above. Each round's own doc is the record.

**Wide-image stage B, waves 4 and 5** (2026-12-02, the desktop; [`wide-image-stage-b.md`](wide-image-stage-b.md)):
the Linux halves build and run in the WSL (`bash -lc`, `-DSDL_X11_XTEST=OFF
-DBOF3X_DXVK_LIBDIR=$HOME/src/b1deps/dxvk-lib`, a `file://` clone into `~/src`, long jobs under `setsid nohup`).
The route check - the tip against stored base hashes of the same day and install - halves the chain (20 runs,
about 70 minutes); ask the owner for the quiet window.

**Wide-image stage D, waves D2 and D3** (2026-12-04, the desktop; [`wide-image-stage-d.md`](wide-image-stage-d.md)):

- **Compare based x86-64 trees with `codegen_same.py --by-function`**: object mode shows about 459 differing
  objects when the two worktrees' source roots differ in length (`__FILE__` strings). The ELF has no by-function
  mode: build the base at a path of the same length, or check that the differences are root strings.
- **A comment that adds or removes lines can move code**: `Low32`'s `__builtin_LINE()` moved 2,342 symbols when a
  header comment shrank (WD2-b). Edit comments in place, keeping the line count.
- **A unit's Fatal raised a modal box on the owner's screen** (the stack watch, during a route run). Only
  `BOF3X_SELFTEST_ONLY` suppresses the box (`log.cpp`). The round's runners ended the game by exact PID at a
  `FATAL:` log line (`FatalWatch` in the round's scratch `wd3p_common.py`, archived 2026-12-28, HANDOFF; not in the
  tree - `tools/input_run.py` notes a `FATAL` line in its status, checked 2026-12-11).

**The x87 round, wave X3** (2026-12-05..06; [`x87-yield-round.md`](x87-yield-round.md) 8.10):

- **The scenario harness has one random stream for all shadow groups**: a unit that adds a fuzz group moves the
  seeds of every later group, so its `'*'` run can Fatal in a group it never touched (X3-b: `effect_x87c`'s A0 trail
  seed wrapped). It is not the unit's bug: check the merged tip's `'*'`, fix the seed in the fuzz file without
  adding a draw, and prove it on the unit's tree where it repeats. A reset for each group was left to the owner.
- A coordinator copy of a unit's `run.py` (WT at `rtip`, the unit's game folder `g`) runs the merged tip's `'*'`
  and self-tests; `sed` mangles Windows paths in it, so patch it with a small Python script that builds backslashes
  with `chr(92)`.

**The x87 round, wave X4 and the end pass** (2026-12-06): the end-pass route runner was
`D:\bof3x-runs\x87\coord-scratch\endpass.py` (from `sample_x1.py`; not in the tree, archived 2026-12-28, HANDOFF); 20 runs took about
80 minutes hands-off.

**The ARM64 round, waves A0 and A1** (2026-12-06, the desktop; [`arm64-linux-round.md`](arm64-linux-round.md)):
the desktop has no aarch64 sysroot, so units compiled with a stand-in (x86-64 glibc headers under aarch64's names,
`~/src/arm64-a0l-sysroot` in the WSL). The Pi's session works from the draft PR's comments, has no SSH from the
desktop, and may write the same file a desktop unit owns (the task-switch probe): read the PR's comments before
merging a unit.

## 6. Cleaning up branches after the DCO rewrite

The rewrite itself is HANDOFF's trap "Every commit wants its `Signed-off-by`"; the cleanup rule is HANDOFF's "A
branch from before 2026-10-04 looks unmerged by an ancestry check". What happened: on 2026-10-12,
`fix/tile-layering`, `tooling/run-speed`, `fix/1003-merge` and `phase-3/round14-plan` all looked unmerged, because
`main` was not their descendant. The owner remembered them as merged, and the owner was right: `git cherry main
<branch>` showed every non-merge commit as `-`, a patch-equivalent copy already in `main`. The ancestry check nearly
put four branches on the owner's decision list.

When cleaning up branches, classify each with `git cherry main <b> | grep '^+'`, which is empty when the branch is
fully merged. Before removing a worktree, check it with `git status --porcelain`.

## 7. Run chains

- **Kill by exact PID** - the HANDOFF trap "Killing a queued chain by a command-line pattern kills its waiters"
  (2026-10-10). The detail: the owner interrupted a six-minute attract run that day by walking up to the machine;
  `Get-CimInstance Win32_Process | where CommandLine -match 'chain_attract_none'` matched that chain and two others
  still waiting, because their launch commands had been `cat > chain_x.sh <<'EOF' ... EOF; bash chain_x.sh`, which
  put the whole script text (naming the earlier chain's finish marker) in their command lines. Each dead waiter
  silently drops its step from the queue. Launch by path (`bash "$SP/chain_x.sh" > out 2>&1`); to stop one, take
  the PID of the `bash.exe` whose command line is exactly that path, plus its runner (`attract_run.py` /
  `input_run.py`) and `BOF3.exe`; then relaunch only what died. The owner's "I think I interrupted the run" means the
  attract window lost the screen: restart that run, not the queue.
- **Never edit a running bash script** (2026-10-29). Bash reads a script as it goes, so an in-place edit (`sed -i`,
  a Python rewrite) of a chain script that is still running makes the running copy fail with "unexpected EOF" or
  run garbage, and any waiter polling for its done line waits for ever. That night a side was added to
  `c1/repeat.sh` while its first invocation was still running; it died at its last line without printing
  `=== done`, and two chained waiters sat idle for thirty minutes of hands-off proof time. Write the change to a new
  file (`repeat2.sh`) or wait for the chain to end; the same holds for any file a running loop re-reads.
- **The launcher returns before the game ends.** `build/bof3x-launcher.exe --game bof3 --no-config` returns (exit
  0) the moment `BOF3.exe` is running. A chained script that runs an in-process job through it (`BOF3X_MP3_COMPARE`
  / `BOF3X_MP3_DUMP`, anything that ends the process itself) must poll for `BOF3.exe` to disappear before moving
  on. On 2026-10-11 the MP3 dump chain went straight to the next step and the following `input_run.py`'s
  `kill_stale` killed the compare at file 108 of 177; the lost two tracks took a second run. `input_run.py` and
  `attract_run.py` wait on the log and the PID for you; a bare launcher call does not. After one, use
  `sleep 5; while tasklist //FI "IMAGENAME eq BOF3.exe" | grep -q BOF3.exe; do sleep 5; done` before the next
  game-using step.
- **In an `a; b` background command, killing `a` starts `b`** (2026-11-19). Such a command sits under two or three
  nested `bash.exe` wrappers. That day the innermost wrapper and then `a.py` were killed to pause a proof chain for
  the owner; an outer wrapper went on to `b.py`, which started games on the machine the owner had just taken back,
  and the new `python.exe` in `tasklist` was dismissed as unrelated without reading its command line. Killing a
  child of a shell is, to that shell, the child ending, and `;` runs the next command whatever the exit code.
  Launch each script of a queue as its own background command, or chain with a stop file the scripts test between
  games (`if os.path.exists(STOP): break`), so a pause is a `touch`, not a kill (HANDOFF's "A detached end-batch
  chain cannot be stopped from an agent session" says the same for agent sessions). If a `;` chain must be stopped,
  kill every wrapper `bash.exe` up the parent chain first (by exact PID), then the script. After any stop, list
  `python.exe` and `bof3x.exe` **with command lines** and account for every one before telling the owner the
  machine is free.
- **A `while pgrep -f "<cmd>"` wait never ends** (2026-11-24): the loop's own `bash -lc` command line holds `<cmd>`,
  so `pgrep -f` matches the waiter itself. Worker agents in the WSL left fifteen of these spinning after the frost
  tail round, and each agent kept showing "waiting on its own background work". Tell workers in the brief to wait
  on a PID (`wait`, `tail --pid`) or run the command in the foreground; afterwards look for leftovers with
  `pgrep -af "while pgrep -f"` and stop them by PID.
- **Windows paths in a bash chain** (2026-11-29): `"$R\ref\$name"` in double quotes is a literal `\$name`, so every
  run of a chain wrote to one folder `ref$name`, and the same slip in a `mklink` line made a junction named
  `game$d`. Build such paths as `"${R}${BS}ref${BS}${name}"` with `BS='\'`, write the script with the Write tool
  (not through a Python or bash heredoc), and look at the first run's output path before leaving the chain alone.

## 8. Proof runs and self-tests

- **Proof runs need a hands-off machine** (2026-10-28). The ten re-hash proof runs were started while the owner was
  at the machine. Two replays exited mid-recipe ("the game exited", no crash, no Fatal), and dragonTransform's
  `Display_DesktopWidth` / `D3d_Scale` page began differing at tick 250, not tick 0: the display changed mid-run.
  The owner confirmed that the game window froze when moved or clicked off (the engine's pause on focus loss, the
  DIV-0004 area of [`DIVERGENCE.md`](DIVERGENCE.md)), and the owner chose to stop the runs, launch the agents, and
  re-run the proof unattended. A replay that pauses and catches up is not the recorded run; the checks then report
  desync, not the build under test. Run game-run proofs (`statehash` check / diff) only in a window when the owner
  is away. If a check shows a desktop or scale page differing from a mid-run tick, suspect the machine, not the
  build. The save-list pages `0x929000` / `0x92A000` / `0x905000` differing from the first save-list read are the
  owner's saves changing since the references were recorded (HANDOFF's "The route pairs stage the owner's save
  list"; method in [`state-hash.md`](state-hash.md)).
- **Quiet as well as hands-off** - the HANDOFF trap "A proof run wants the machine quiet as well as hands-off"
  (2026-11-12, [`image-layer-round.md`](image-layer-round.md) 6a). What it adds: some of the five false route
  differences had each side's two runs equal and the sides apart, and the loaded runs had 64 extra ticks; each was
  identical when run again with nothing else on the machine. Do not launch builds or build agents during a proof
  chain; a recheck is a second run of the new side, then a whole quiet re-run.
- **Self-tests need a clean launcher directory.** The headless self-tests (`BOF3X_SELFTEST_ONLY=1
  BOF3X_SHADOW='*'`) launched as `build/bof3x-launcher.exe` read `build/bof3x.ini` - the owner's play settings,
  which carry `cheat.exp=10` - and `battle_flow` then mismatches in every round (`Battle_EnemyDefeated`,
  2026-10-07): the ini sets the cheat environment before the self-tests compare against Capcom's code, so the
  comparison is of a cheated function. From a copy of the launcher and DLL in a directory with no ini, narrow and
  wide both pass. Copy `bof3x-launcher.exe`, `bof3x-launcher-dev.exe`, `bof3x.dll` and `bof3x.exe` to a clean
  directory before a self-test run, or point `--launcher` at such a copy; treat a `battle_flow` failure beside the
  play ini as the ini, not the code. The missing-`bof3x.exe` dialog (2026-10-27) is HANDOFF's "Never run anything
  unattended that can show a dialog". In October 2026 each `'*'` run took about ten minutes; the hosted suite has
  since grown to 25 to 40 minutes ([section 4](#4-gates-before-a-pr)).
- A quit-ended recipe copy must lose its `end` line (HANDOFF's 64-bit round trap).

## 9. Captures

- **The game writes its own captures; prefer that path.** The owner sometimes puts a black screen cover over the
  game at night to keep the room dark. Screen-grab captures (the old `tools/input_run.py` path, `ImageGrab`) then
  come back solid black on both sides, and the compare reported the pairs "identical" - a false pass (batch `ab25`,
  2026-09-23; only a brightness check revealed it). Memory-based checks (oracle, `mem_dump`, frame hash) were never
  affected. The HANDOFF trap is the window-grab line ("A black screen cover makes grabbed captures black").
- **Since 2026-09-24** `input_run.py` sets `BOF3X_SHOT_DIR` and the DLL reads the render target back
  (`render::SaveFrame`), so the cover and whatever is on top no longer matter, and `--no-front` leaves the window
  alone. The owner explicitly values not having focus stolen during validation runs ("less risk of interrupting
  something"). The grab is only a fallback when the file is missing. Captures made this way are the target's size,
  not the old 640 x 480 window grabs, so both sides of an A/B must be made the same way.
- Run recipes with `--no-front`. If a run's log lacks `shot ... saved to` lines (an older build, or `SaveFrame`
  failing), the grab fallback is in play: check that captures are not all black (mean brightness above 2) before
  reporting an A/B as identical. The compare tool of 2026-09-23, `shots_compare.py`, is in the main checkout's
  gitignored `analysis/`, not in `tools/` (checked 2026-12-11).
- An all-original side cannot write its own frames: HANDOFF's trap of that name.

## 10. Recipes and routes

- **A `shot` line is a frame of the route** - the HANDOFF trap of that name (2026-09-30, repaired in `9689c71`).
  What it adds: the ad-hoc splitter added 3 to 26 shots to copies of the owner's recordings (and to three committed
  recipes); the owner watched a replay miss a fishing catch that the unshotted recipe caught. When adding named
  shots by hand, decrement the neighbouring `wait` / `hold` by the shot's N, and check that the total (`wait` +
  `hold` + shot N) equals the recording's.
- **Slot 6 is the recipe save-write slot.** `tools/recipes/balioAndSunder_2.txt` ends by writing a save to slot 6
  (`bof3/BISLPS06.DAT`). The owner, 2026-10-03: they left that slot open deliberately, so the recipe can write there
  repeatedly and the save-write calls can be checked. A replay overwriting a real slot looks like damage to the
  owner's saves; here it is intended. Do not cut the final save out of the recipe or treat a changed `BISLPS06.DAT`
  as a problem. The other slots are the owner's. `bossAndFlash.txt` loads slot 4, which works only while slot 4
  equals `tools/recipe_saves/bossAndFlash.DAT` (gitignored: the recipe saves are copies of the owner's slots).
- **Routes on Western disc-only installs: check the confirm button before the load.** Since PR #85 (button sigma,
  [`button-sigma.md`](button-sigma.md)), a Western PSX or PSP-EU disc-only install boots with its own release's
  buttons: confirm on cross. The owner's recipes were recorded on the play install (the Japan release, circle
  confirms), so on such an install the title ignores every circle and the whole run stays at mode 1, area 0 (seen
  2026-10-18, whelpBoss on psx-eu and psp-eu). The harness reports it as "done" with no error. The title and load
  menu run before any save's words apply; after the load the save's own (Japan) words take over, so later presses
  are right as recorded. For such a run, use a scratch copy of the route with `hold circle` -> `hold cross` for
  presses before the load frame (about 300 for whelpBoss), outside the tree. Before trusting a disc-only run, check
  that its mode / area left 1 / 0. [`button-routes.md`](button-routes.md) has the R2-confirms-everywhere convention
  for new routes.
  - **Contradicted 2026-10-23 on psx-us** (branch `111-amalgam-death`): the title and load menu ignored cross and
    took circle; the unmodified owner route (ropeAndAmalgam) loaded fine, and the cross-swapped copy sat at the
    title. Check which button a Western install confirms on before swapping; it may have changed after PR #85, or
    differ between psx-us and psx-eu / psp-eu.
  - **Confirmed 2026-10-26 on psp-eu** (the spell sweep, harness root `ss1026\rv`): after the load the battle
    confirms with circle. The sweep's own presses with `--confirm cross` never opened the ability window (every
    cast "until 0x904AA2 timed out"); `--confirm circle` passed at once. Only presses before the load are the
    release's; the `combat` route's head confirms with R2 and needs no swap.
- A scratch copy of a recipe loses its save, and a recipe with no `# save` header loads slot 0: HANDOFF's traps of
  those names.

## 11. Shell and editing traps

- **`docs/DIVERGENCE.md` has mixed line endings:** edit it with the Edit tool, never a Python read/write (one
  rewrite made a 30k-line diff). A script that finds a ledger heading anchors on `"\n#### "`.
- **A bash heredoc turns `\\` into `\`** and can leave a NUL in a Python source (HANDOFF's "A Python `'''` string
  or a bash heredoc eats backslashes"). It happened again 2026-12-02 to a Python patch, and a doc with non-ASCII
  bytes needs `encoding='utf-8'`: write such scripts with the Write tool and `chr()`.
- **The same trap in doc edits** (2026-11-29): a Python heredoc run through the Bash tool halves backslashes, so
  `D:\bof3x-runs` in an inserted doc line became `D:` plus a backspace character, twice, once committed. For any
  inserted text with a backslash, write the text or the edit script to a file with the Write tool and have Python
  read it; after a doc edit, `grep -c $'\x08'` the file before committing.
- `cmd //c mklink /J` fails from Git Bash: make junctions in PowerShell.
- **Git Bash mangles `/mnt/...` arguments to `wsl`:** prefix `MSYS_NO_PATHCONV=1`, or put the commands in a script
  file.

## 12. Engine and data traps

Lifted from retired fix and round notes on 2026-11-15. Each is a fact about the game or the port that cost time
once.

- **Text speed and scripts** (issue 121, DIV-0158, [`issue-121-lift-stall.md`](issue-121-lift-stall.md)): scenes
  are scripted against Fast's one-glyph-a-frame pace. Any text-speed change must close a page no earlier than Fast
  would, or exact-count waits in Capcom's scripts deadlock. For a cutscene stall on instant text, peek the kind-2
  object's script position and `Field_Kind2Hold`, not only the scene counter; a one-frame mash reproduces it.
- **Palette rows** (DIV-0204): HANDOFF's trap "A map's spare palette rows feed the compass and the place plate"
  (rows 9..11, 3 and 5). Never assume a row is free because the map's tiles do not name it.
- **Doors** (DIV-0191): HANDOFF's trap "A door reached from a plain cell acts on the last place a link armed" (a
  door or stored-exit cell; an unbounded plate lookup, or a warp). `AreaMap_Corners` are the mesh: raising them
  lifts the drawn tiles.
- **Crafted saves:** a craft that sets the party must set block +0x74C (party set) or the load crashes. A created
  save must write +0x12 = 1 (`Scenario_SubInit` seeds event flags 0..127 from the exe's table when it is 0).
- **Staged fights** (the boss sweep, [`boss-sweep.md`](boss-sweep.md)): a kind swap cannot stage a boss. Cut 3
  frames before the fight byte, never in a talk; goto fights need `view` and the actor's +0 flag fixed; the scenario
  does not resume after a staged fight.
- **Captures** (DIV-0142): a capture that draws nothing is the page's contents at compose time - check the upload
  queue and the page words before suspecting the pool.
- **Battle side-target crash:** a side-target enemy skill crashing early in a session: check `0x904B50` first
  (D397; Defend fills it, so it needs an enemy acting first in a fresh session).
- **Enemy "seen" byte:** it reads "kind beaten before" in Capcom's code (DIV-0187).
- **Sound** (D354): HANDOFF's trap "A DLL-side table that holds a DirectSound buffer must be told before
  `Snd_LoadBank` releases it".
- **Quicksaves** are bound to the build that made them (DIV-0145 refuses another build's).
- **Furigana rules** ([`readings-audit.md`](readings-audit.md)): a plain rule keyed on a dictionary form rewrote
  516 placements; measure every rule's reach before showing it. The owner approves rules into
  `data/furigana/readings.toml` themselves.
- **`:twin` place rows** are linear neighbours; `:imm` / `:immref` rows are not (issue 139;
  [`exe-immediate-places.md`](exe-immediate-places.md)).
- **Layering A/B root:** `lay141` and its `lay-installs.toml` are gone and not in the archive (checked
  2026-12-30); [`block-layering.md`](block-layering.md) section 2 says what it held, for the next DIV-0071 question.
