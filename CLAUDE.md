# BreathOfFire3PCPort — session bootstrap

A **living-game** renovation of the 2001 Chinese PC port of *Breath of Fire III*
(`BOF3.exe`, x86-32, 2001-04-18): fix its bugs, modernise its platform, and
reach source that can be changed and extended.

**Read at session start:**

1. This file.
2. [`docs/STATUS.md`](docs/STATUS.md) — what is true today, and
   [`docs/HANDOFF.md`](docs/HANDOFF.md) — what to pick up next.
3. [`docs/PLAN.md`](docs/PLAN.md) — what we intend and why. Target analysis, the
   three candidate architectures and why C won, the phased path.
4. [`docs/DIVERGENCE.md`](docs/DIVERGENCE.md) — the ledger. Read before changing
   any game behaviour.
5. [`docs/README.md`](docs/README.md) — where notes you produce go.

Status is deliberately **not** restated here — it went stale within a day the
one time it was. `STATUS.md` is authoritative.

## The one distinction that governs everything

There are two Breath of Fire III projects in this account and they have
**deliberately opposite invariants**:

| | `BreathOfFire3Recomp` (sibling) | **this repo** |
|---|---|---|
| Nature | **Archival** — preserve the PlayStation release as it was | **Living** — change and extend the game |
| Correctness is | Matching original hardware | Matching *intent*, deliberately chosen |
| Divergence is | A defect to be root-caused | The deliverable |

Do not import the archival invariant here, and do not export this repo's
liberties there. Concretely: a change that would be a bug in the sibling repo
may be exactly right here — **provided it is in the ledger.**

## Hard rules

1. **Never commit game data.** `BOF3.exe`, `DAT/`, `BGM/`, `SND/`, disc images,
   the AVIs, and anything extracted or dumped out of them. `.gitignore` covers
   the files; it does not cover a paste into a doc, an issue, or a commit
   message. This rule is also load-bearing for the licensing path — the
   engine/data split is what keeps a commercial handoff possible
   ([`docs/LICENSING.md`](docs/LICENSING.md) §3), so it is not relaxable for
   convenience. The one exception is screenshots for the launcher and the
   top-level README, in `docs/images/` only, on the terms in
   [`docs/LICENSING.md`](docs/LICENSING.md) §3 (which also names the two
   frames the project's site shows) - never an asset extract presented as a
   picture.
2. **Unledgered divergence is a bug.** Every intentional behavioural change gets
   a [`docs/DIVERGENCE.md`](docs/DIVERGENCE.md) entry: what the original did,
   what this does, why. This is cheap now and very expensive to retrofit — it is
   what keeps "we changed this" and "we broke this" distinguishable years from
   now.
3. **Addresses are load-bearing constants.** A number like `0x497740` is a
   function in `BOF3.exe`. Never refactor, reformat, or "clean up" one without
   knowing what it points at. Inherited from `bof3ext`'s rule 3 and it gets more
   dangerous as this codebase grows.
4. **No stubs.** A reimplemented function is fully implemented or it aborts
   loudly. `return 0;`, `// TODO`, `// for now` in a function that has replaced
   original code is a silent behavioural fork that will cost weeks to find.
5. **`bof3ext` is a peer project, not a base.** The foundation of this project
   is Capcom's binary; `bof3ext` is an independent derivative of that same
   binary with a different goal, and this project is another. Read it freely and
   cite it — its findings are *facts about Capcom's binary* that we rediscover
   and, per the evidence rule, verify independently anyway. Do not vendor its
   code, do not inherit its architecture, and do not describe this project as
   built on it. (It also ships no `LICENSE`; its author licenses his other work
   MIT, so that reads as an oversight — but the plan vendors nothing, so it
   gates nothing.) See PLAN §4 and §7.

   **Vendoring copyleft would end the commercial path**, since we cannot grant
   terms we do not hold — and for GPL specifically there is no workaround, not
   merely a permission to seek ([`docs/LICENSING.md`](docs/LICENSING.md) §4).
   Reading, citing and reimplementing from a description stay fine.
6. **Keep "what it was" and "what it should be" separately answerable.** The
   PSX disc decides what the original behaviour *was*. This project decides what
   the game *should do*. The second answer must never quietly overwrite the
   record of the first.
7. **Every commit is signed off.** Commit with `git commit -s`: each non-merge
   commit carries a `Signed-off-by: Name <email>` line, the owner's, in every
   kind of session - local, cloud, or an agent in a worktree. CI checks it on
   every pull request (`.github/workflows/dco.yml`;
   [`CONTRIBUTING.md`](CONTRIBUTING.md) says what the line certifies, and
   [`docs/LICENSING.md`](docs/LICENSING.md) why the project wants it). Before
   opening a PR, read `git log --format=%B <base>..HEAD` for it. A commit
   without one is not repaired by a silent history rewrite: seven from cloud
   sessions cost a rewrite of 185 commits and of every hash the docs cited
   (2026-10-04, `docs/HANDOFF.md` traps) - ask the owner first.

## Related repositories

Cloned beside this repo where a machine has them (`CLAUDE.local.md` says
which); clone one beside it if a task needs it.

| Path | What it is |
|---|---|
| `../BreathOfFire3Recomp` | The archival sibling. Source of the PSX name corpus (~677 names, counted in `docs/overlay-transfer-feasibility.md`), `names/*.toml`, `symbols.toml`, and `docs/PC_PORT_CROSS_REFERENCE.md` — read that one early. |
| [`bof3ext`](https://github.com/TheRealBiggs/bof3ext) | Not kept locally. TheRealBiggs' hook layer — a **peer** derivative of the same Capcom binary, read in the early investigations and cited where a finding came from it. Reference only (rule 5). |
| [`bof3ext_resources`](https://github.com/TheRealBiggs/bof3ext_resources) | Not kept locally. Translated text (360 files under `Text/`), fonts and HD textures. Reference only (rule 5). |

## Environment notes

Machine-specific notes are **not in this file**: the interpreter's name, the
toolchains, where Ghidra and the game data are, what is installed. Each
machine keeps its own in `CLAUDE.local.md` in the repo root, which is not
tracked and which Claude Code loads with this file. So a session sees its own
machine's notes and no other machine's.

- In a worktree the file is not there: read the main checkout's
  (`git worktree list` names it first).
- With none on the machine, say so and check before trusting a tool or a
  path (`python` or `python3`, which compiler is on `PATH`), then write one.
- A change to a machine goes in that machine's file, not here.

## Conventions for agents

- Findings go in `docs/` — see [`docs/README.md`](docs/README.md) for naming,
  status headers, and the evidence rule.
- Project status lives in `docs/STATUS.md`; next actions in `docs/HANDOFF.md`;
  unscheduled proposals in `docs/IDEAS.md`. This file changes only when the
  *rules or shape* of the repo change.
- **Non-game player-facing text is written in ASD-STE100 Simplified Technical
  English**: the launcher, its dialogs and messages, and any other text a
  player reads outside the game - short sentences, active voice, one word for one
  meaning, labels that say what the control does (issue 124). **Never the
  game's own text**: scripts, dialogue, menus, item and place names and their
  translations keep their own voice and are not rewritten under this rule.
- **Evidence over assertion.** A claim about the binary cites the measurement
  that produced it. This is inherited from the sibling and survives the
  archival/living split intact — the living project still needs to know what is
  true, it just gets to decide what to do about it.
