# An install against the release: which pieces are stale

**Status:** DONE (built and measured 2026-10-17 on `install/recipe-version`; the
launcher's prompt built, not yet seen by the owner). Extended 2026-10-25 on
`launcher/faster-upgrade` (section 5): the second-language and mod layers and
`opt` measured and reused, the row layers built side by side, kept pieces
hard-linked - an unchanged upgrade of the owner's seven-source install 248 s -> 31 s.

HANDOFF item 11. A player's install is built once by the importer from their own
discs (`importer.py setup`, [`install-sources.md`](install-sources.md) 5). A new
release brings a new launcher, DLL and importer, but the install's cache - the
exe image `base/exe/data.bin`, the language layers, the sound effects, the movie -
stays what the old importer made. Until now the only guard was
`exe_image.cpp`'s `FilledSince()`, a hand-kept list of exe ranges an older image
left as gaps: a fix nobody listed there stayed silent.

The owner's calls (2026-10-17): **prompt, then rebuild** (no starts nothing);
staleness covers **the exe image and the cache recipe**, and more - **each piece
judged on its own**, so a rebuild makes only what changed.

## 1. Measured records, not declared keys

Every piece of the cache is built inside a `build_reuse.Step`
(`tools/build_reuse.py`), which records in `<cache>/build-keys/<step>.json`
what the step was *measured* to read:

| Part | How measured |
|---|---|
| **code** | each function of `tools/` that ran, by file and qualified name, with a digest of its compiled body (bytecode, names, constants, flags; no line numbers). `sys.monitoring` `PY_START`, `DISABLE` after the first call: about free. A tool the step runs (`loc_build.py`) runs in the setup's own process (`build_reuse.run_tool`, since 2026-12-14: section 6) and records into the same step through `BOF3X_STEP_RECORD`, from its import of `build_reuse` on, as a child Python once did. |
| **globals** | every data-like module-level value of a loaded `tools/` module whose name a recorded function's code names (`co_names`): a constant table, `FMV_ARGS`. Digested with every `tools/` module **loaded anew** (a fresh interpreter until 2026-12-14), so a memo filled during the build never counts. |
| **data** | every file of the release's data (`SHIPPED_DATA`: `recipes/`, `fixtures/`, `exe_maps/`, ...) the step opened, with its sha256 - an audit hook on `open`. |
| **inputs** | what the caller names: source discs, the player's ffmpeg, digests of earlier steps' output (a language layer keys on `base/dat` and `base/exe`). |

A step's record **holds** when the Python, the inputs, and every function,
global and data file it lists digest the same. A function the step did not run
cannot have changed what it made, unless a function it did run changed to call
it - and that function's own digest catches that.

**Memos.** A value one step caches and a later step reads would be read
unmeasured, so every step starts with the memos of `tools/` emptied: every
`functools.lru_cache`, and the module-level memos in `build_reuse.MEMOS`.
`build_reuse.py lint` (run by `importer.py check`) fails on a module-level
global a setup tool writes at run time that `MEMOS` does not list.

The steps: `base` (identify, recipe, base policy, every chunk), `snd` / `snd-psp`,
`bgm`, `exe`, `loc-<tag>`, `opt`, `manifest`, `fmv`, `opt-<psp layer>`,
setup's mod layers and second-language layers (each named for its layer,
`ruby-<mod>-<base>` and `ruby-<second>-<main>`, section 5), and setup's
`game-pc` and `game-install`. Reused when their record holds: `snd`, each
`loc-<tag>`, `opt`, each PSP layer, each `ruby-` layer, and the movie by its own
rule (`fmv_reusable`, bit-exact arguments). The rest are rebuilt each setup
(seconds; section 5 has the numbers).

## 2. `importer.py stale` and the launcher

`importer.py stale --home H` judges each record against the release (code,
globals, data; not the inputs, which are the player's): `stale <step>\t<reason>`
lines then `stale N` and exit 1, or `fresh` (0), or `none` (2, no cache). A
cache with no measured records - any cache built before this change, which has
`<step>.txt` keys - is `stale cache`, once.

The launcher (`launcher.cpp`, `sources_dialog.cpp` `SourcesCheckStale`) runs it
before the settings, only for the install the Sources page made (the home's
`game\` and `cache\`, no other cache named, no self-test or `--no-config`). A
fresh answer is remembered in `stale-checked.txt` (the cache's root) by the
launcher's and the importer's sizes and write times, so an unchanged release
asks nothing at the next start. Until 2026-10-21 it was `build-keys\checked.txt`,
and `stale()` took any `.txt` there for an old release's key: after the first
fresh answer, every later release judged the whole install stale (the review
of PR #81). The stamp moved out, and `stale()` ignores that name. Paths among
a step's globals (`ROOT`, `RECIPE`, ...) are digested relative to the release
since the same day, so a moved install no longer reads as changed; records
written before it read as changed once. Stale: a message box names the pieces; yes opens the Sources page,
which builds at once (`SourcesDialogRun`'s `rebuild`) and starts the game when
done; no starts nothing. A check that cannot run is logged and the game starts.

`FilledSince()` stays as the DLL's backstop for an image whose gap crashes (a
cache named by `BOF3X_CACHE` or `cache=`, which the launcher does not judge).

## 3. Measured (2026-10-17, this machine, `psx-us` alone, home `C:\Users\kerok\rv`)

| Run | Time |
|---|---|
| first setup | 270 s (movie 141, `loc/en-US` 62, `snd` 46, chunks 10) |
| `stale` after it | `fresh`, 0.6 s |
| setup again, nothing changed | **62 s**: `snd`, `loc/en-US`, the movie taken from the cache; `stale` fresh after |

What one change reaches (`stale` on that install, each change put back after):

| Change | Stale |
|---|---|
| a comment, or a new function, in `importer.py` | nothing |
| `cmd_verify`'s body (setup never runs it) | nothing |
| `psp_exe.TWINS` (read only when the recipes are generated) | nothing |
| a row of `recipes/exe-psp.tsv` (what the #77 fix changes) | `exe` |
| `loc_build.run_upscaler` (not run for a layer) | nothing |
| `xa.importer_snd`'s body | `snd` |
| `FMV_ARGS` | `fmv` |
| `recipes/pc-zh.toml` | `base`, `exe`, `loc-en-US`, `manifest` |

A setup after the `exe-psp.tsv` change rebuilds `exe`; a language layer is
rebuilt too only if the image's bytes changed (its input is `base/exe`'s digest).

## 4. Not done

- The launcher's prompt has not been seen in a real start (the owner's eye).
- `psp_layers.py`'s `[psp_layers]` manifest table is written outside any step;
  a change to its writer alone is not seen.
- A Python a step starts other than `loc_build.py` and `ruby_build.py` must
  import `build_reuse` to be recorded; there is none today. A `ChildStep` whose
  child recorded nothing keeps no record (section 5), so such a piece is
  rebuilt each time rather than wrongly kept.
- Not reused, each a second or two: `base` (the chunks), `bgm`, `exe`,
  `manifest`, the PC game's copy and the game folder's layout. Unpacking a
  `.zip` source (about 1 s each warm) is redone each setup; keeping the
  unpacked image would cost its size on disk.

## 5. The upgrade made fast (2026-10-25)

The owner's upgrade of 2026-10-25 (`game\setup.log`: the PC folder, five PSX
discs, two PSP discs, the furigana mod) took 179 s, and **124 s of it was the
twenty second-language layers** (`ruby_build.py second`, every ordered pair of
five held languages), built one after another and never reused - they were
outside any step. `opt` (10 s) was measured but always rebuilt, and every kept
piece was copied out of the previous cache. Three changes:

- **The reading-row layers are steps.** `build_reuse.ChildStep` records only
  the child Python a step starts (`subprocess.run(cmd, env=st.env())`; a
  `run_tool` run in the same process since 2026-12-14, section 6), so
  several can be open at once from threads; `Step`'s one recorder per process
  forbids that. Each second-language pair and each mod layer is one, named for
  its layer, with inputs beside the measured code: the text layers the builder
  reads (`loc/<lang>`, `loc/<over>` and `loc/zh-CN`, by `tree_digest`), the
  mod's readings file, and the installed SudachiPy and dictionary versions
  (`build_reuse.packages("sudachi")`: third-party code nothing measures).
  `ruby_build.py` imports `build_reuse` first. `data/furigana` joined
  `SHIPPED_DATA`, so a change to `jp-charset.toml` is seen (the furigana mod
  reads it; the second-language pairs read no data file) - and
  `make_release.py`, which ships that list, now ships its 20 KB too. `opt` is
  taken whole with its rows (`build-keys/opt.rows.json`) when its record holds;
  its inputs now name the sources as well as the layers.
- **The second-language builders run side by side**, one per processor
  (until 2026-12-14, when they ran one after another in one process:
  section 6; `build_second_layers`, a thread pool; one builder took 6.4 s and peaked
  near 35 MB). The log lines, the swaps into `opt/` and the manifest rows
  follow in the pairs' order, so the cache is the same bytes whatever order
  they finish in. A failure leaves no record for its pair, removes every
  pair's work folder and stops the setup as before.
- **Kept pieces are hard-linked, not copied** (`build_reuse.take`): the new
  cache sits beside the old one and the swap deletes the old, so the link is
  what remains; a file system without links gets a copy. **The rule this
  adds:** a taken file is shared with the previous cache until the swap, so no
  step may write into one in place - replace it (remove, then write). Every
  step does today. A forced failure after the takes (a builder made to exit 1)
  left the previous install byte-identical, 12,148 files of 12,148.

Also: `_globals` asks a fresh interpreter (the modules loaded anew since
2026-12-14, section 6) for each module value once per run,
not once per step (about half a second each, some forty steps a setup).

Measured on this machine, a copy of the owner's home
(`C:\Users\kerok\bof3x-runs\fastup`):

| Run | Total | Second-language rows | `opt` | mods |
|---|---|---|---|---|
| before (old code, cold file cache) | 248 s | 138 s | 11.6 s | 15.8 s |
| new code, the row layers' first records (built in parallel) | 66 s | 22 s | 9.8 s | 3.8 s |
| again, nothing changed | **31 s** | 1.7 s | 0.2 s | 0.6 s |
| a statement added to `FontPlan.advance` (run only by `second`) | 94 s* | 24 s | 0.2 s | 0.7 s |

\* 34 s of it one stalled unpack (`psp-jp`; about 1 s in every other run).

Every file of the cache and the game folder was the same bytes as the old
code's (12,148 files) but `manifest.toml`, whose `built =` time differs. With
the statement added, `stale` named exactly the twenty pairs (not the mod,
which does not run that function); setup rebuilt those twenty and kept the mod.

## 6. One process (2026-12-14)

The Android install round ([`android-install-round.md`](android-install-round.md)
8.3; the owner's call 9) takes every child Python out of a setup, on every
system: an app has no Python program to start. `build_reuse.run_tool(script,
argv, env=None)` runs a tool in the setup's own process the way a child ran
it, and `_globals` loads the modules anew in the same way:

- every loaded `tools/` module is taken out of `sys.modules` for the run, so
  the run imports its own (a module's globals, `loc_build`'s disc state
  among them, start as a new interpreter has them), and the first ones are
  put back after it; `sys.argv`, `sys.path`, the environment, the working
  folder and the three streams are saved and put back, also when the tool
  raises; the streams are `StringIO`s, so no file descriptor is used;
- a `SystemExit` gives the exit code and stderr text a child gave, and an
  uncaught exception its traceback from the script's own first frame, so
  each failure message a player sees is the same text; `KeyboardInterrupt`
  goes through;
- the run's record is the child's: the step's recorder is off for the run,
  and the run's first `import build_reuse` (which gets the process's one
  module back) starts the run's record when `BOF3X_STEP_RECORD` names a
  step, as the import did in a child; it is added to the step's runs at
  the run's end. `ChildStep` keeps its meaning: only the builder's run is
  recorded.
- the step's runs are held in memory (`build_reuse._Runs`; 2026-12-14, unit
  I1-m): `BOF3X_STEP_RECORD` names them (`bof3x-step-<n>`) where it named a
  temporary file of `tempfile.mkstemp` while the runs were child Pythons,
  and a run is recorded only when the name is a step open in this
  process. So a disc's setup writes no file outside its home and needs no
  `TMPDIR` ([`install-sources.md`](install-sources.md) section 6.4 shows
  it).

The second-language builders now run one after another, in the pairs'
order, up to the first that fails (one recorder and one `sys.stdout` cannot
serve threads): on a computer with many languages that step takes longer
than in section 5's table, which had them side by side. The sites:
`build_reuse._globals`, `importer.build_languages` and
`build_languages_disc_only` (`loc_build.py all`),
`player_sources.build_second_layers` (`ruby_build.py second`, which ran
with `-I`), `mods.build_layer` (a reading-row mod's builder) and
`disc_patch_build.run_loc` (`disc_patch_build.py _loc`). The mods
self-test still starts `mods.py` as a child; it is not a setup's step.

**Progress through a run (2026-12-14, unit I1-m).** A run's stdout and
stderr stay captured, so a tool cannot print a setup's progress line. It
calls `build_reuse.progress(part, done, total)` instead: the call goes to
the sink setup set with `build_reuse.progress_sink` (`player_sources._Lines`,
which writes the setup's own stdout), and does nothing when no setup
listens (the tool run alone, a check). It works through a run because
`build_reuse` is the one module a run does not load anew. A tool that the
run loads before its own `import build_reuse` does not import it to report
(that import starts the run's record); it takes `progress` from
`sys.modules` if a setup has it loaded (`xa._say`, `seq._say`,
`exe_tables._say`, `region_diff.tree_hashes`). Neither `progress` (this
module's code) nor the sink is measured: the recorder is off while the
sink runs, and a function it calls then is not disabled for the step, so
a later call of it from the step's own code is recorded. A change to the
lines alone makes no step stale; the tools' calls to `progress` are in
their own code and are measured. [`install-sources.md`](install-sources.md)
section 4 states the lines.

## 7. The second-language rows only when asked (2026-12-14)

The owner's call (DIV-0156 as amended 2026-12-14): `setup` builds the
`ruby-<second>-<main>` layers only with `--second-rows` (the Sources page's
box, `second_rows=`). Without it no pair's step runs, so the new cache holds
no such layer and no `build-keys/ruby-<second>-<main>.json`: `stale` has
nothing of them to judge, and an install without them is never offered a
rebuild for them (`fresh` measured on both kinds,
[`reading-row-second.md`](reading-row-second.md) 5a). A player who turns the
box on after a build builds from the Sources page; that setup takes every
other piece from the cache as any setup does and builds only the pairs (63 s
against 212 s for the whole install, two languages). A setup without the
switch over an install with the rows drops them. The launcher's start turns
the box on for an ini with no `second_rows=` line when the home's cache holds
such a layer, so an install from before the change keeps its rows; nothing
of this reads the cache's records.
