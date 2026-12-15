# The music's synthesis on its own thread: a round, staged

**Status:** DRAFT, 2026-12-15. Staged, not started: no code of it exists.
Asked by the owner the same day ("it would be worth it to run the
synthesizer in a separate thread ... write up a doc staging that for the
next session"). Staged on branch `fix/inn-resume-ahead` (PR 376), whose
kept-state resume (D447) this design leans on. Section 1 is measured;
section 2 is read from the tree at that branch and cites its functions;
sections 3 to 7 are a plan and have run nowhere.

## 1. Why

The sequenced music (DIV-0087) is a software model of the PlayStation's
sound chip. Stepping its 24 voices sample by sample runs on the game's
thread, inside the frame's wait (`Music_Pump`, from `Sound_Tick`) and inside
the logic of a song's first frame (`Music_Start`). On the PlayStation the
chip did that work and the main processor only ran the sequencer on a timer.

Measured on the Windows desktop (Ryzen, RTX, Windows 11), build of
`fix/inn-resume-ahead`:

- **The route `balioAndSunder_2`, smooth motion on** (`BOF3X_INTERP=1`,
  `BOF3X_RENDER_API=sdlgpu`, present mode mailbox, the window in front,
  `BOF3X_FPS_LOG=2 BOF3X_DATLOG=1`; one run, 592 s, 17,744 passes, cut by
  `input_run.py`'s ten-minute limit 543 frames after the boss's files
  loaded): engine mean 29.97 a second, 1% low 26.81, 0.1% low 23.47, longest
  50.9 ms; presented mean 59.94, 1% low 48.12, 0.1% low 38.95, longest
  37.7 ms. No pass without a frame; every pass showed its in-between.
- **Of 35,487 pictures, 203 came more than 20 ms after the one before.**
  Sorted by what ran in the pass before each (a script over the `frame`
  lines: a frame after a pass with logic of 3 ms or more is the logic's;
  else a `Sound_Tick` of 3 ms or more in that pass or the one before is the
  music's; else an in-between's build of 3 ms or more): the music's 166,
  the in-between's own build 19, the logic's 17, 1 none of these. The split
  is by timing, so a few may be misfiled.
- **`Sound_Tick` took 3 ms or more in 1,200 passes**, 11.2 ms at most. Each
  is one `Music_Pump` decode of half the ring. The first evening's probe
  (2026-12-14, an attract run): all 307 ticks over 2 ms were the pump, 4 to
  6 ms each, 10.8 ms at most, about one in twelve frames.
- **A song's first frame** costs 9 to 12 ms of logic, resumed or not (the
  route `genmelFlier`: 8.9, 11.6, 9.5 and 10.4 ms at its four starts). That
  slips one picture by as much and no frame is lost.
- **Logic is not the cause**: its 99th percentile in that run is 0.2 ms.

What the round is for: the pictures' pace with smooth motion on. The
engine's own 30 a second loses no frame to the music today.

Not measured: a second run of the route (the spread between runs is not
known), the boss fight itself, the laptop and the Pi with smooth motion.

## 2. What is true today

Names are the tree's; `rg` them, since line numbers move.

**The ring.** The music's buffer is two halves of `kHalf` = 0x12000 bytes
(18,432 samples, 0.418 s). `Music_Start` (`src/game/platform/music.cpp`)
makes the stream, and `Music_CreateBuffer` writes the first half before the
buffer plays. `Music_Pump`, called from `Sound_Tick` on every spin of the
frame's wait, asks which half's notify event is signalled, decodes that half
into `Music_Staging` (`Music_Decode` -> `music_seq::Decode`, or the MP3
path's `LoopDecode`) and writes it (`SndBuf_Write`). So the synth is 0.42 to
0.84 s ahead of the ear, and `sound::g_ring` counts it: `written`, and
`half_base[2]`, the stream sample each half begins with.

**The synth's owner.** `music_seq.cpp`'s `g_s`: `synth` (a
`psx::MusicSynth`), `tail` and `tail_on` (DIV-0250: the last song's notes
under a new one started in the same frame), the song and bank. Every call on
them is on the game's thread: `Begin` (Play, StopAndRunOut, the tail's
swap), `Decode` (Render, the tail mixed in, SetMono), `Stop`, `Release`,
`Level`'s caller, `Fold` and the loop's jump samples, `RenderTail` (the
ring-out, DIV-0173 as amended), `Snapshot`, `Prepare` and `FastForward`
(D447), and the quicksave's rebuild.

**Threads that exist.** The game's; the log's writer; the crash reporter;
D447's `PreparedThread` (`bof3::os::StartThread`, two events, a job with its
own copies of the song and bank, and an atomic cancel flag) - the fall-back
since the kept state became the default; and SDL's audio thread, which mixes
the buffers under `sound_sdl.cpp`'s `g_lock` (a `std::recursive_mutex`).

**Who reads the synth's position.** These assume the synth stands exactly at
`g_ring.written`:

- `music_resume::HeardFolded` and `music_seq::Fold` (the resume point: the
  device's heard sample, folded by the loop the synth has passed).
- `music_seq::Snapshot(g_ring.written)`: the kept states, one before each
  half, tagged with that count. `Prepare` copies the newest at or before the
  heard sample.
- `sound::RingOutArm` / `RingOutTick` / `music_seq::RenderTail`: a stop keys
  the notes off where the synth stands and renders their release over the
  ring ahead of the play cursor.
- The quicksave's SOUND (`sound_ours.cpp`): it stores the heard sample and
  rebuilds the synth by `ResumeSkip`; it checks that the synth's stream is
  `Music_File`'s track (`g_ring.track_stream`).
- `music_seq::Begin`'s DIV-0250: whether the old song still sounds.

**The MP3 path** (`music=mp3`, or an install with no sequenced cache)
decodes on the same thread in the same pump. Its cost was never measured.

**The self-tests** (`BOF3X_SHADOW=sound`, `music_seq::SelfTest`) drive
`Music_Start`, `Music_Decode` and `Music_Pump` with stand-ins and compare
what is rendered with an oracle synth, bit for bit; some run where a thread
cannot start (`Prepare`'s `now` argument exists for that).

## 3. The design proposed

**One half rendered ahead, by a worker thread; the game's thread copies.**

- A worker (the shape of `PreparedThread`) holds one job: "render the next
  half". When `Music_Start` or `Music_Pump` has handed a half to the ring,
  it signals the worker, which renders the following half (`Decode`'s body,
  the tail's mix included) into a second staging buffer and sets a `ready`
  event. That takes 4 to 6 ms of another core and is done about 0.4 s
  before the ring wants it.
- `Music_Pump` then only copies: it waits on `ready` (already set in the
  normal case), writes the half to the ring, and signals the worker again.
  If the worker is not done, the pump waits for it. That is never worse than
  today's decode in place, and it is the whole behaviour: no silence, no
  skipped half (rule 4).
- **The synth is then one half ahead of `g_ring.written`**, and section 2's
  readers would all be wrong by 18,432 samples. The answer is the kept
  state: the worker takes the synth's copy before it renders (today's
  `Snapshot`, moved to it), so the state at `g_ring.written` is always in
  hand. Every reader or writer of the synth on the game's thread first
  **quiesces**: it waits for the worker to be idle, and if a half is
  rendered ahead and not yet written, it throws that half away and puts the
  synth back from the copy (0.05 ms measured for a copy, D447). From there
  the code is today's, unchanged, with the synth at `g_ring.written`.
- The calls that quiesce: `Begin`, `Stop`, `Release`, `RenderTail`,
  `Prepare`, `FastForward`, `Fold` and the loop-jump readers, the mono
  setting's change, the quicksave's take and rebuild, `SelfTest`. `Decode`
  called directly (the self-tests, `ResumeSkip`'s MP3 loop) also quiesces
  and renders in place.
- After a quiesce the next pump finds no half ready and the worker renders
  it then; the pump waits. So the one frame after a stop or a start is as
  today. Start the worker's job at the end of `Music_Start` so a song's
  second half is under way at once.
- **The song's first frame.** `Music_Start` still renders the first half on
  the game's thread (the buffer plays in that frame). To take that 4 to 6 ms
  out too, the first half could be shorter, or rendered while the file
  loads; leave it for a second step and measure first.
- **The MP3 path** is left on the game's thread in step one. The same worker
  can take it later; `g_loop`'s state has the same position problem and no
  kept copy, so it needs its own answer.

**Why not the other shapes.**

- *The whole pump on the worker* (decode and `SndBuf_Write`): the ring's
  bookkeeping, the notify events and Capcom's `Music_Finished` flag would
  all cross threads, and the hosted self-test compares the pump call for
  call with the original.
- *A deeper queue* (several halves ahead): more to throw away at each
  quiesce, and a kept copy per half. One half already takes the decode off
  the game's thread.
- *The synth behind a lock, rendered by SDL's audio thread on demand*: the
  purest form of the hardware, but it removes the ring, which DIV-0092,
  DIV-0173, DIV-0250 and the quicksave are all written against.

## 4. What must stay true

- **The samples.** What the ring is given must be, bit for bit, what today's
  build gives it, for a whole song and across a stop, a start in the same
  frame (DIV-0250), a ring-out, a resume of each of the three kinds
  (battle, DIV-0169's morning, DIV-0177's jingle) and a quickload. A
  rendered half thrown away and rendered again from the kept copy must be
  the same half: add this as a self-test case (render ahead, quiesce,
  render again, compare).
- **The state hash.** The synth is the DLL's state, not the game's; the ten
  routes' hashes must not move (`docs/state-hash.md`).
- **The quicksave.** A take while a half is rendered ahead stores the heard
  sample as today; `kSnapVersion` should not need to change. Check a take
  and a load inside the ring-out and inside a fade (the fault of 2026-12-14:
  the quicksave's Fatal when `g_ring.track_stream` was cleared).
- **Where no thread starts**, the pump renders in place as today (as
  `Prepare` does): the self-tests' hosts, and any platform where
  `StartThread` fails.
- **A switch**, tooling only: `BOF3X_MUSIC_THREAD=0` for the decode in
  place, to compare runs. No player setting.

## 5. Ledger

No sample changes, so no new divergence by rule 2's meaning; but the round
changes when the music's work is done and adds a thread, and DIV-0087 is
where a reader will look. Add an "Amended" line to DIV-0087 naming the
worker, the switch and the measurements, and a `known-defects.md` entry
(the next free number: D447 is the last entry, and a comment in
`Music_Start` cites a D448 that has no entry - give that one its entry or
correct the comment in the same pass) for the
in-between's slow pictures as found in section 1.

## 6. Steps

1. **Before numbers.** Run `balioAndSunder_2` twice more with section 1's
   switches and `--minutes 20` (the first run was cut at ten minutes), and
   `shop` and `genmelFlier` once each with `BOF3X_INTERP=1`. Keep
   `frame_times.py`'s head and the count of gaps over 20 ms by cause. Two
   runs give the spread that one run did not.
2. **The worker and the quiesce**, sequenced path only, with the switch.
   Self-test: the bit-for-bit cases of section 4.
3. **After numbers**, the same runs. Expected, not promised: the music's
   166 gaps gone, the presented 1% low near the mean.
4. **Checks before the PR** (`docs/session-practice.md` section 4): hosted
   `BOF3X_SHADOW='*'`, the exe host, the moved base, every tool step of
   `checks.yml`, `width_census --check`, `frame_census build --check`. Build
   Linux in the WSL (`CLAUDE.local.md`); the thread helpers are `bof3::os`'s
   and exist there.
5. **The owner's ear and eye**: a play with smooth motion on, a few battles,
   the inn, a quicksave and load in a fade. Add the row to
   `owner-review.md`.
6. **Second step, only if step 3 shows it is worth it**: the song's first
   frame, and the MP3 path.

## 7. Open questions for the owner

- Whether the MP3 path is in this round or the next. Its pump cost is not
  measured; the owner's install has `music=pc` in its ini.
- Whether the Linux machines run the before and after too (the Pi draws on
  the CPU when headless, so its picture pace says little about the music).

## 8. Traps already paid for

- `std::int64_t` is `long` on 64-bit Linux and Android: a `long long*`
  passed for it built on Windows and broke three CI builds (2026-12-15).
- `width_census --check` refuses a new `long long` or `uintptr` in a live
  file; `frame_census --check` refuses growth of a large function's frame
  (`music_seq::SelfTest` is at its limit: new locals there are `static`).
- A divergence in the order of the original's calls fails the hosted
  self-test unless it is behind a switch armed after the self-tests
  (`sound_st::g_stop_cuts`' pattern).
- A task's stack slice is 16 KB (D444): buffers on the game's thread are
  `static`. The worker has its own stack, and its buffers must not be the
  game thread's statics.
- `frame_times.py`'s presented figures need the window in front; a run with
  `--no-front` is not comparable with one without.
