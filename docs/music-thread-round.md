# The music's synthesis on its own thread: a round, staged

**Status:** MEASURED, 2026-12-15: step one is built on branch
`music/synth-thread`, PR 377 (section 9: what was built, where it departs
from section 3, and the numbers). **Step two is built on the same branch
(section 11: measured, built, and the numbers):** a stream's first pump no
longer waits, and a song's first frame renders a quarter of its first half.
The ring-out's render was left on the game's thread, by the desktop's
measurement. **The Pi's recheck (section 12) shows that render to be a whole
frame there; step three, the ring-out's notes rendered on the thread, is
built on branch `music/ring-out-thread` (section 14): no ring-out tick is
left on the desktop, the Pi or the laptop. Their reruns found a wait it
had put into two frames; that is fixed (14.6), by their runs of the fix
too.** Not heard or seen by
the owner; the MP3 path is as it was (the owner's order); the Linux
laptop's recheck is section 12.1; Android is not run. Sections 1 to 8 are the staging
text as written before the build, kept as the record of the plan.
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

## 9. As built (2026-12-15, branch `music/synth-thread`)

**What was built.** Section 3's worker, with one change of shape: **the
thread renders from copies, and the seam's own synth is never stepped by
it.** When `music_seq::Decode` has given half the ring (`sound::kHalf`
bytes: `Music_CreateBuffer`'s first half and every `Music_Pump`), it copies
the synth, and DIV-0250's tail when one is mixed, and the thread
(`AheadThread`, the shape of `PreparedThread`) renders the half after it
from the copies into a buffer of its own. The next `Decode` of that size
and mono setting copies that buffer out and exchanges the pointers: the
copies become the seam's synths. So `g_s.synth` stands at
`sound::g_ring.written` at every moment, as before, and section 2's readers
(`Fold`, `Snapshot`, `Prepare`, the quicksave's take, DIV-0250's test in
`Begin`) need no quiesce and are unchanged. Section 3 had the thread step
the seam's synth and put a kept copy back at each quiesce; the copy is made
either way, and this way a reader cannot forget to ask.

- **What throws the half away** (`AheadDrop`: the thread is told to stop at
  its next 1,024-sample piece and waited for): `Begin`, `Stop`, `Release`,
  `FastForward`, and a `Decode` of another size (the ring-out's
  `RenderTail`) or the other mono setting. That `Decode` renders in place,
  as before. Nothing else writes the seam's synths.
- **`Music_Finished`** is set on the game's thread when the half is handed
  over, as `Decode` set it when it rendered there; the thread only reports
  that the song ended.
- **Where no thread starts** every half is rendered in place: one log line,
  once.
- **`BOF3X_MUSIC_THREAD`** (tooling): `0` every half in place | `check`
  each half is rendered both ways, the second on the game's thread from a
  second copy, and the game stops if the bytes, the song's end or the
  tail's counts differ.
- **The log:** at each stream's release, one `DIV-0087    track NNN: N
  halves of the ring rendered ahead ...` line: the count, the thread's time
  for a half, the copy's time, how many were given and thrown away, and the
  longest wait of the game's thread for one.
- Not built, as planned: the MP3 path (its pump decodes on the game's
  thread), and the first half of a song (`Music_Start` renders it in the
  song's first frame).

**The proof that the samples are the same.**

- The self-test's case 9 (`AheadSelfTest`, `BOF3X_SHADOW=sound`): one run of
  the seam - a looping song, the same started over itself (the tail kept
  and copied), a half thrown away and rendered again, a `Decode` of 4,096
  bytes, a half at the other mono setting, a stop and its ring-out, a
  once-only song to its end - in place, and again with each half made ahead:
  the same 1,257,508 bytes, `Music_Finished` and the tail's flag after each
  call included; 9 halves taken, 6 thrown away. Made ahead **on the
  caller's thread**: a self-test runs under the loader's lock, where a new
  thread does not start (the first build of the case hung there).
- On the thread itself, `BOF3X_MUSIC_THREAD=check` on the route
  `genmelFlier` (a battle, DIV-0250's start in the stop's frame, the item
  jingle and DIV-0177's resume from a kept state): Windows, 420 halves in
  five streams, each the bytes of the half rendered on the game's thread;
  the Linux build in the WSL, 421. No difference, so no stop.
- **The WAV dump cannot show it.** Two runs of `genmelFlier` with
  `BOF3X_MUSIC_THREAD=0` differ from each other in 7.08 M of 16.2 M sample
  frames, from 17.4 s on; `0` against the thread differs in 6.95 M, from
  24.1 s. The pump's time against the dump's clock moves from run to run
  whatever the build ([`wav-dump.md`](wav-dump.md)'s "equal sample for
  sample" was two runs of `combat.txt`, in October).

**The numbers.** The Windows desktop, the route `balioAndSunder_2` to its
end (21,836 passes, 728.6 s), `BOF3X_INTERP=1 BOF3X_RENDER_API=sdlgpu
BOF3X_FPS_LOG=2 BOF3X_DATLOG=1`, `--no-front`, the machine otherwise idle,
two runs of each side in turn. Slow pictures are those more than 20 ms
after the one before, sorted by section 1's rule (the script reproduces
section 1's 203 = 166 + 19 + 17 + 1 from that run's log).

| | thread off, run 1 | run 2 | thread on, run 1 | run 2 |
|---|---|---|---|---|
| Passes with a `Sound_Tick` of 3 ms or more | 1,504 | 1,504 | 23 | 24 |
| Slow pictures, of 43,671 | 251 | 246 | 39 | 41 |
| - the music's | 218 | 213 | 2 | 4 |
| - the logic's | 14 | 14 | 14 | 14 |
| - the in-between's build | 18 | 18 | 22 | 22 |
| - none of these | 1 | 1 | 1 | 1 |
| Presented, 1% low (mean 59.94 a second) | 48.04 | 48.15 | 52.31 | 52.23 |
| Presented, 0.1% low | 39.70 | 39.58 | 42.80 | 42.51 |
| Engine, 1% low (mean 29.97) | 26.95 | 26.92 | 29.39 | 29.35 |
| Engine, 0.1% low | 24.08 | 24.12 | 25.62 | 25.39 |
| Longest pass, ms | 47.8 | 48.9 | 48.0 | 48.2 |

- No pass of the four runs was without a frame, and every pass showed its
  in-between.
- **What is left with the thread on.** The 23 or 24 long ticks: the first
  pump of each stream comes in the frame of `Music_Start` or the one after,
  and waits for a half the thread began a moment before (the two runs'
  log lines, the longest wait of each stream: 2.6 to 6.3 ms; 8.4 to 9.7 ms
  in the three streams of track 151 and in track 085's, where the thread's
  own longest render was 10.3 to 14.9 ms).
  The logic's 14 are unchanged: among them each song's first frame, which
  still renders its first half (section 3's second step). The longest pass
  is not the music's on either side.
- The thread's render of a half: 4.6 to 7.4 ms, the mean of each stream.
  The copy of the synth, on the game's thread: 0.04 to 0.30 ms, the longest
  of each stream.
- `genmelFlier`, one run a side (11,052 passes): a `Sound_Tick` of 3 ms or
  more in 435 passes with the thread off, in 10 with it on.
- A first pair of `balioAndSunder_2` ran while this session's CI steps did:
  its thread-off side lost 1,418 frames to the load and is not in the
  table. A timing run wants the machine idle.

**Gates run** (2026-12-15, the desktop): hosted `BOF3X_SHADOW='*'` exit 0
(13,107 `shadow` lines; the only `MISMATCH` lines are `gte_ratan2`'s under
control words the game never sets, "logged, not the gate"), the exe host
and the moved base exit 0; every `python tools/` step of `checks.yml`;
`frame_census build --check` (the new case is its own function, not
inlined: inlined, `SelfTest` grew 16 bytes); the i686 and x86-64 Windows
builds; in the WSL the Linux x86-64 build, `linux_tree.py --check` and
`fnptr_census.py --check`.

**Not done, not measured.**

- With the window in front (every run above is `--no-front`, compared with
  its like; section 1's run was in front and its thread-off figures agree:
  1% low 48.12).
- The routes `shop` and a second `genmelFlier` with the thread on and off
  under the same idle conditions; the laptop and the Pi; Android; ARM64.
- The owner's ear and eye ([`owner-review.md`](owner-review.md)).
- Section 6's step 6: the song's first frame and the MP3 path. The log's
  `waited` figure and the 14 logic pictures are what it would remove.

## 10. Step two, staged (2026-12-15; built since: section 11)

Asked by the owner on 2026-12-15 after step one: stage the pump's
remainder and the song's start for a next session; **the MP3 path stays as
it is**; **the Linux laptop, the Pi and Android run after these two are
done**, once, on the finished thing. 10.1 is measured; 10.2 and 10.3 are
plans and have run nowhere.

Start from a `main` that has PR 377, or from its branch.

### 10.1 What is left, measured

From `bsq_t1_1.log` (section 9's first thread-on run; the root
`C:\Users\kerok\bof3x-runs\mt1215`, scratch, gone when the branch has
merged - run the route again for a log). The route starts 14 streams.

**The 23 passes with a `Sound_Tick` of 3 ms or more**, by where they fall:

- **14 are in the pass of a `track NNN from the cache` line or the pass
  after it**: 3.5 to 9.1 ms. This is the first pump of a stream: the ring's
  notification at offset 0 comes as the buffer starts to play, so the pump
  asks for the second half within a frame of `Music_Start`, and waits for
  the thread, which began that half when `Music_Start`'s own `Decode`
  ended. The log's `waited` figure is this wait.
- **9 are far from any start** (156 to 3,135 passes after the last one):
  `Frame_Counter` 157, 165, 1110, 1717, 2807, 5102, 9586, 9590 and 15288,
  4.2 to 9.4 ms. **Their cause is not established.** The log has
  no line at them (`BOF3X_MUSIC_LOG` was off). What can do it, read from
  the code and not measured: a pump after a `Stop` (the half made ahead was
  thrown away, so that `Decode` renders in place); `sound::RingOutTick`
  (`sound_ours.cpp`), which calls `music_seq::RenderTail` from `Sound_Tick`
  and renders a cut song's notes on the game's thread; a pump that waited
  because the thread was late. Three of them (1110, 1717, 2807) come 3 passes
  before the next stream's start and just after the open of
  `AFLDKWA.DAT`, so a scene change's stop is the first suspect.

**The logic's 14 slow pictures** are the same 14 with the thread off and
on. Two of the 23 passes above have a logic of 6.3 and 6.8 ms
(`Frame_Counter` 837 and 7873): a song's start. Section 1 measured 9 to
12 ms of logic at four starts on `genmelFlier`. What that time is made of
is not measured: `Music_Start`'s first half (5 to 6 ms by the thread's own
times) is in it; `music_seq::LoadFile` (the file read and parsed, the
bank read and parsed when it changes), `Begin`'s `StopAndRunOut` (the last
song's notes run out unheard, up to ten seconds of samples stepped with
none mixed), `LoadBank` (the bank copied into the synth) and the resume
(`FastForward`'s kept state: 2 to 4 ms, D447) may be.

**A correction to what this session told the owner:** the first half
cannot be "rendered while the song's file loads". `Music_PlayEax`
(`sound.cpp`) calls `g.music_load_file` and `g.music_start` one after the
other in one call: there is no frame between them.

### 10.2 Piece one: the pump's remainder

1. **Name the nine.** Add to `music_seq.cpp` a log line, under
   `BOF3X_MUSIC_LOG` or always when it costs 3 ms or more (as D447's "was
   replayed in this frame" line names itself), for each render on the
   game's thread: which call (`Decode` in place after a throw-away, with
   what threw it away; `RenderTail`; the wait for the thread, already
   counted). Run `balioAndSunder_2` once with section 9's switches. Do not
   design 2 and 3 below before this: they are written for the suspects.
2. **The first pump of a stream** (the 14). Two ways; measure before
   choosing.
   - *Begin the second half sooner.* It cannot begin before the first half
     is rendered (it goes on from that state), so the gain is only what
     lies between `Decode`'s end and the first pump: little.
   - *Do not wait.* When the pump finds the half not ready, it returns and
     hands it over on a later spin of the frame's wait (`Sound_Tick` runs
     on every spin). The ring has room: the cursor needs 0.418 s to reach
     the half asked for. **What it costs:** `sound::g.msg_wait` has already
     taken the notification (the events are auto-reset: `Music_SetNotify`,
     `create_event(nullptr, 0, 0, nullptr)`), so the pump must remember
     which half it owes; `Music_Finished`'s stop and `g_ring.half_base` /
     `written` move with the write, not with the notification; and a stop,
     a release or a start with a half owed must settle it. This changes
     the order of the original's calls, so it goes behind a switch armed
     after the self-tests (`sound_st::g_stop_cuts`' pattern, section 8),
     and the hosted pump test keeps Capcom's order.
   - If the thread's render is the limit at a start (track 151's and
     085's waits are 8.4 to 9.7 ms because their halves took the thread
     10 to 15 ms - find out why those streams: a battle's start, or the
     tail's second synth), the answer may be in 10.3 instead.
3. **A pump after a throw-away**, if step 1 names it: after `AheadDrop` in
   `Stop`, begin the half again at once from the stopped synth
   (`AheadKick`), so the pump that follows a stop finds it made. Then only
   the calls that truly change the stream (a start, the resume) cost a
   render in place. **The ring-out**, if step 1 names it: `RenderTail`
   renders until the notes are silent, on the game's thread, once a stop;
   it could be given to the thread as a job of its own kind, but the
   ring-out writes over the ring ahead of the play cursor at once
   (DIV-0173 as amended), so it has a deadline of its own. Measure its
   cost first; it may be small enough to leave.

### 10.3 Piece two: a song's first frame

1. **Measure the split first.** Time `LoadFile`, `Begin`'s run-out,
   `LoadBank`, the resume and `Music_CreateBuffer`'s `Decode` each, in one
   log line a start (`DIV-0087    track NNN started: ...`). The routes
   `genmelFlier` (a battle, a jingle, a resume) and `balioAndSunder_2`.
   The design below assumes the first half is most of it; if the run-out
   or the bank is, the plan changes.
2. **A shorter first write** (the plan, if the first half is the cost).
   `Music_CreateBuffer` renders the whole first half (18,432 samples,
   0.418 s) before the buffer plays, but the cursor moves 1,471 samples a
   frame. So: render a first piece in place (a few thousand samples; pick
   it from the measured render time and leave several frames of margin),
   let the thread render the rest of the first half and then the second,
   and write each to the ring when it is ready, from the pump.
   - **The samples must be the same stream**, only written in pieces: the
     first piece and the rest are one `RenderMix` run cut at a piece
     boundary (`kPiece` = 1,024 samples; `Decode` already renders in
     pieces and the result does not depend on where a call ends - the
     self-test's case 9 has a `Decode` of 4,096 bytes inside a stream).
   - **The bookkeeping.** `g_ring.half_base[0]` and `written`, the kept
     state before each half (`Snapshot`), the heard sample
     (`music_resume::HeardFolded`), the ring-out and the quicksave's take
     all assume a half is whole once counted. Either count the first half
     only when its rest is written, or give the stream a short state "the
     first half is owed" that every one of those settles first (render the
     rest in place: never silence, rule 4). A stop, a second start or a
     quicksave in the song's first frames is the case to test.
   - **The device.** `sound_sdl.cpp`'s mixer reads the ring on SDL's audio
     thread under `g_lock`. A piece that arrives late is heard as what the
     ring held before. Check what a new buffer holds (zeros, or the last
     stream's samples) and keep the margin generous.
   - **Capcom's order** changes (`Music_CreateBuffer` decodes less, and a
     write is added), so: behind a switch armed after the self-tests, as
     10.2's.
3. **The run-out and the bank**, if step 1 shows them: the run-out is the
   chip stepped with nothing mixed, and could run on the thread on the old
   synth while the new song starts on the second one (DIV-0250 already
   keeps two synths), but what `Begin` decides from its result (the log
   line, the tail kept or not) is decided in the frame. Do not design this
   before it is measured.

### 10.4 What must stay true, and the proof

Section 4 holds. In addition:

- **`BOF3X_MUSIC_THREAD=check` must cover every new path**: a piece
  written late, a half owed and settled. Extend `AheadCheck` to them. A
  case that needs the thread itself cannot be a self-test (the loader's
  lock); the self-test's case 9 runs the logic on the caller's thread.
- **`BOF3X_MUSIC_THREAD=0` stays the pump and the start as they were
  before step one.**
- **The WAV dump is no proof** (section 9). The mixer's own capture
  (`BOF3X_MIX_PCM`, DIV-0173's amendment) is what shows a late piece or a
  gap at a start: use it for 10.3.
- **The owner's ear at the song's start**: D448's tick was found there by
  ear and not by any capture taken before the mixer.

### 10.5 Steps

1. The two log lines (10.2 step 1, 10.3 step 1) and one run of each route.
   Write what they show into this section before building.
2. Piece one, then piece two, each with the switch, the check and the
   self-test case; `balioAndSunder_2` twice a side on an idle machine after
   each (section 9's table is the "before": 23 and 24 long ticks, 39 and
   41 slow pictures, 14 the logic's).
3. Section 6's step 4 gates.
4. Then, once, the Linux laptop, the Pi and Android (the owner's order),
   and the owner's ear and eye.

Traps beyond section 8's: run nothing else while a timing run measures
(section 9: a pair run beside CI's steps was lost); a self-test that starts
a thread hangs, it does not fail; `input_run.py` on an ini-less launcher
copy wants `--game <repo>/game/game` and `--env
BOF3X_CACHE=<repo>/game/cache`, and `genmelFlier` wants `--env
BOF3X_TEXT_SPEED=1`.

## 11. Step two, as built (2026-12-15, branch `music/synth-thread`)

### 11.1 What the two log lines showed (10.5 step 1)

Two lines, always on, tagged `D449`: `Sound_Tick took N ms in frame F: ...`
for every tick of 3 ms or more (the pump, the ring-out, the jingle, the
fade, and the sequencer's own account of its part: `music_seq::Cost`), and
`track NNN started in frame F: Music_Start N ms (...)` at every sequenced
start. One run of each route before anything else was built (`bs_a.log`,
`flier_a.log`; the root `C:\Users\kerok\bof3x-runs\mt2`, scratch).

- **A song's start is its first half's render and nothing else.** 14 starts
  on `balioAndSunder_2`, 6 on `genmelFlier`: `Music_Start` 4.5 to 6.4 ms, of
  it 4.2 to 6.0 the render of the 73,728 bytes; **9.2 to 10.8 ms at the five
  starts with DIV-0250's tail under them** (a battle's start: two synths
  stepped). The file's read 0.1 ms, its parse under 0.05, the bank's file
  0.0 to 0.3, the bank into the synth 0.0 to 0.4, the last stream's release
  under 0.05, the resume under 0.05 (made ahead, D447), the run-out 0.0 to
  0.1 and once 1.0 (7,497 samples). So 10.3's step 3 (the run-out and the
  bank) has nothing to remove.
- **The 14 long ticks at a start** are the wait for the second thread's
  half, as section 10.1 said: 3.2 to 4.8 ms, 8.4 to 10.4 at the starts with
  a tail (the thread renders two synths too).
- **The nine far from a start are the ring-out.** `RenderTail` on the
  game's thread, 4.5 to 8.8 ms for 70,472 to 140,528 bytes (the notes
  until they are silent), at `Frame_Counter` 157, 837, 1110, 1717, 2807,
  5102, 7873, 9586 and 15288; and **the pump after it**, 4.2 to 4.8 ms
  (frames 165, 1717, 5102, 7873, 9590), which rendered in place because the
  ring-out's `Decode` of another size had thrown the half away and nothing
  began another. Section 10.1's first suspect (a pump after a `Stop`) was
  the second of these; `RenderTail` was the first.
- **Which of them a picture pays for** (`slow.py` in the root: each slow
  picture with the `D449` lines of its pass and the one before). On
  `balioAndSunder_2`, of 37 slow pictures, 16 stand at a start: the frame of
  `Music_Start` (the logic's) or the pass of the first pump (the music's).
  **A ring-out with no start beside it made no slow picture** on either
  route (seven of them); the two that stand at one (837, 7873) share the
  frame with a start. The other 21 are the in-between's build and have no
  music line.

### 11.2 What was built

- **The pump does not wait** (10.2 step 2, the second way).
  `music_seq::HalfReady` is false while the thread still renders the half;
  `Music_Pump` then keeps the notification it took (`g_pump_owes`, 0 or 1)
  and gives that half on a later spin of the frame's wait. `Music_Start`
  and `Music_Release` forget it; after a `Stop` the half is not live, so
  the next pump renders it in place, as before. The ring's count moves with
  the write, as it always did.
- **A half is begun after the ring-out** (10.2 step 3): `RenderTail` ends
  with `AheadKick`, so the pump that follows finds its half made.
- **The ring-out's own render stays on the game's thread.** Measured: 4.5
  to 8.8 ms, about once a scene change, and no slow picture of its own. To
  move it, the seam's synth would stand behind the ring's count until the
  thread was done, and the ring-out writes ahead of the play cursor with
  20 ms of room: a deadline of its own for no picture gained.
- **A stream's first half in two parts** (10.3 step 2).
  `Music_CreateBuffer` calls `music_seq::DecodeFirst`: 4,096 samples
  (`kFirstBytes`, four pieces of 1,024: 93 ms of sound) rendered in the
  call, zeros after them, written to the ring as before; then `FirstGo`.
  The thread's job is the other 14,336 samples and then the half after:
  it renders the rest from its copies, **writes them to the ring itself**
  (`bof3::SoundSdl_Write`, under the mixer's lock), leaves copies of the
  synths as they then stand (`mid`), and goes on. The thread writes, not
  the pump, so a long frame at a song's start (a scene's load) cannot
  make the rest late.
  - **The seam's synth stands 14,336 samples behind the ring's count**
    until `Settle` has taken `mid` (a wait for the thread only inside the
    3 to 8 ms the rest takes). `Settle` is first in everything that reads
    or steps the seam's synths: `Decode`, `Fold`, `Snapshot`, `Prepare`,
    `Stop`, and through `AheadDrop` in `Begin`, `FastForward`,
    `RenderTail` and `Release`. This is the "first half is owed" state of
    10.3; section 9's "no reader can forget to ask" holds no more for this
    one window, and a new reader of `g_s.synth` must call it.
  - The rest is never cancelled (it is the stream's own); only the half
    after it is. `Music_Release` waits for it (`music_seq::Quiesce`)
    before the ring is released.
  - Only with our sound layer (`SoundSdl_On`) and a thread; otherwise the
    whole half in the call, as before.
- **`BOF3X_MUSIC_THREAD=half`** (tooling) is step one alone: the first half
  whole in its frame, the pump waiting, no half after the ring-out. `0` is
  still the pump and the start as they were before step one; `check` covers
  the new path (the rest is rendered again on the game's thread at
  `Settle` and compared, bytes and the tail's counts).
- Capcom's order of calls changes only where these are on, and they are
  armed with the thread, after the self-tests.

### 11.3 The same samples

- **The self-test's case 9, a third run** (`AheadRunCase(2)`): the same run
  of the seam with each of its three starts' first half in two parts (the
  rest through the job's own write, into the place the ring has it) and
  the half begun after the ring-out: the bytes of the run rendered in
  place, 1,257,508; 9 halves taken, 7 thrown away, 3 first halves. On the
  caller's thread, as the second run.
- **On the thread:** `BOF3X_MUSIC_THREAD=check` on `genmelFlier`, Windows:
  426 halves and rests in five streams, none different.
- A split first half is the same `RenderMix` run cut at a piece boundary:
  the same `Render` calls of 1,024 samples in the same order.

### 11.4 The numbers

`balioAndSunder_2` to its end, section 9's switches, `--no-front`, the
machine idle. "Step one" is `bs_a.log` (this session, the two log lines
only), which agrees with section 9's table (23 and 24; 39 and 41).

| | step one | step two, run 1 | run 2 |
|---|---|---|---|
| Passes with a `Sound_Tick` of 3 ms or more | 23 | 9 | 9 |
| - the longest, ms | 10.6 | 8.6 | 8.7 |
| Slow pictures, of 43,671 | 37 | 28 | 26 |
| - the music's | 2 | 2 | 2 |
| - the logic's | 14 | 4 | 4 |
| - the in-between's build | 20 | 21 | 19 |
| - none of these | 1 | 1 | 1 |
| The logic's longest frame, ms | 15.7 | 7.9 | 7.4 |
| Presented, 1% low (mean 59.94 a second) | 52.57 | 53.00 | 53.11 |
| Presented, 0.1% low | 42.96 | 45.52 | 45.46 |
| Engine, 1% low (mean 29.97) | 29.37 | 29.63 | 29.67 |
| Engine, 0.1% low | 25.53 | 27.86 | 27.92 |

- **`Music_Start`**: 1.1 to 1.7 ms, 2.4 to 2.8 at the starts with a tail
  (4.5 to 10.8 before); of it 0.9 to 1.2 and 1.9 to 2.5 the render of the
  16,384 bytes.
- **The rest of a first half on the thread**: 3.3 to 4.8 ms, 7.0 to 7.7
  with a tail, of the 93 ms it has.
- **The game's thread waited for no half**: `waited 0.0 ms at most` in
  every stream of the three runs.
- **The nine long ticks left are the nine ring-outs**, 4.5 to 8.6 ms; the
  pump after each no longer renders.
- **The logic's four slow pictures** are battle starts (frames 926, 1541,
  2104) and one scene's start: a logic of 4.0 to 7.9 ms of which
  `Music_Start` is 2.4 to 2.8. The rest is not the music's and is not
  looked into here.
- `genmelFlier`, one run a side: a `Sound_Tick` of 3 ms or more in 10
  passes and 3 (the three ring-outs); slow pictures 20 and 13, the music's
  3 and 0, the logic's 7 and 1.

**Gates run** (the desktop): the hosted sound self-test and the three
self-test gates of section 9; `width_census`, `os_census`, `tu_census`,
`frame_census build --check` and the three ledger checks; the i686 and
x86-64 Windows builds; in the WSL the Linux x86-64 build,
`linux_tree.py --check` and `fnptr_census.py --check`. Not run here:
`ast_cast_census.py` (the local x86-64 folder has no compile database; CI
runs it), and `=check` on the Linux build.

### 11.5 Not done, not measured

- The ring-out's render (above: left, by the desktop's measurement;
  section 12 is the Pi's, which says otherwise, and section 13 the plan).
- The MP3 path (the owner's order).
- **The Linux laptop and Android**, which the owner ordered to run once
  after step two: not run (the Pi: section 12). On a slow machine the question is whether
  the thread brings a first half's rest inside its 93 ms; the stream's
  release line gives the time (`first halves had their rest from the
  thread (N ms at most)`).
- With the window in front. The owner's ear at a song's start: a late rest
  would be a gap 93 ms into a song, and D448's tick was found there by ear.
- Whether the log lines cost anything a player could see: they read the
  clock five times a spin of the wait and are always on (the owner,
  2026-12-15: an outside measurement of a release package is not wanted).

## 12. The Pi's recheck of step two (2026-12-15, as its session reported)

Asked by the owner after PR 377: the Pi's and the laptop's sessions were
sent the branch and what to run. **This section is the Pi's session's
report, not a measurement of this session's**: its logs are on the Pi
(`~/bof3x-runs/mt377/`) and were not read here. The laptop's is 12.1.

The Pi 4 (4 Cortex-A72 at 1.8 GHz), build `da1d8f41` (PR 377's tip), preset
`linux-aarch64`, in a window on the Pi's GPU with real audio, `--no-front`,
`--direct --only-slot0`, `BOF3X_SCALE=2`, the machine otherwise idle. Every
run ended with the recipe done. `balioAndSunder_2` had not run on the Pi
before.

- **The check.** `genmelFlier` under `BOF3X_MUSIC_THREAD=check`: 11 + 14 +
  90 + 297 + 14 = 426 halves and rests in five streams, each the bytes of
  the same one rendered on the game's thread. The desktop's count.
- **A first half's rest has room.** The thread took 33.0 ms at most of its
  93 ms (the check run; 32.8 and 32.7 on the timing runs): 14.6 to 18.1 ms
  with one synth, 29.9 to 32.8 at tracks 151, 155, 165 and 085 (a tail
  under them). The game's thread waited 0.0 ms at most in every stream.
  `kFirstBytes` stays.
- **`balioAndSunder_2`**, `BOF3X_INTERP=1 BOF3X_FPS_LOG=2 BOF3X_DATLOG=1`,
  21,834 passes:

| | `=0` | `=half` (step one) | step two, run 1 | run 2 |
|---|---|---|---|---|
| `D449 Sound_Tick took` lines (3 ms or more) | 1,507 | 34 | 10 | 10 |
| The longest `Sound_Tick`, ms | 42.5 | 41.9 | 37.6 | 37.5 |
| `Music_Start`, ms | 19.3 to 54.5 | 19.3 to 54.5 | 5.0 to 12.4 | and one of 39.8 |
| The logic's longest frame, ms | 59.7 | 61.2 | 45.5 | 41.5 |
| Pictures more than 20 ms late, of about 43,100 (the Pi's own count) | 2,853 | 1,540 | 1,493 | 1,510 |
| Presented, 1% low (mean 59.14 to 59.21) | 24.21 | 30.47 | 31.42 | 31.94 |
| Presented, 0.1% low | 15.63 | 15.64 | 17.93 | 18.40 |
| Engine, 1% low (mean 29.97) | 16.38 | 17.73 | 17.92 | 18.17 |
| Engine, 0.1% low | 10.38 | 10.28 | 10.48 | 10.72 |

- **The ten long ticks left are ten ring-outs, 20.6 to 37.6 ms each**: the
  same frames in both runs (157, 837, 1110, 1717, 2807, 4796, 6653, 8346,
  13100, 20223), each `the pump 0.0, the ring-out N`. `RenderTail` is about
  a whole 33 ms frame on the Pi, where it is 4.5 to 8.8 ms on the desktop.
  It is the largest cost of the music there. Section 11.2 left it on the
  game's thread because it made no slow picture on the desktop; that does
  not hold on the Pi.
- **One start paid 33.8 ms for the run-out** (track 049 in frame 21386: a
  `Music_Start` of 39.8 ms): DIV-0250's unheard run of the last song's
  notes, on the game's thread in `Begin`. The desktop's largest was 1.0 ms.
- Most of the Pi's slow pictures are the drawing's (190 to 204 passes a run
  showed no frame); they were not sorted by cause. The longest engine pass,
  113 to 117 ms on every side, is not the music's.
- Nobody heard the runs.

### 12.1 The laptop's recheck (2026-12-15, as its session reported)

The same ask, the same standing: **the laptop's session's report**, its
logs on the laptop (`~/bof3x-runs/mt1215/`), not read here. Ryzen 5 3500U,
Radeon Vega 8 (RADV); build `da1d8f41`, preset `linux-x86_64`;
`input_run.py --host linux --direct`, **headless** (offscreen video, dummy
audio: nothing could be heard), one run at a time, the machine otherwise
idle. Its slow pictures are counted by section 9's rule and not sorted by
cause.

- **The check.** `genmelFlier`: 427 halves and rests in five streams (11,
  14, 90, 298, 14), none different.
- **A first half's rest**: 31.9 and 31.1 ms at most of the 93 (13.7 to
  18.3 ms for most starts; 28.2 to 31.9 at tracks 151, 085, 155 and 165).
- **`balioAndSunder_2`**, section 9's switches, 21,835 passes, two runs a
  side in turn:

| | `=0` | `=half` (step one) | step two |
|---|---|---|---|
| `D449 Sound_Tick took` lines | 1,510 and 1,510 | 31 and 31 | 10 and 10 |
| The longest, ms | - | 48.2 and 49.2 | 24.2 and 29.0 |
| Pictures more than 20 ms late | 742 and 737 | 225 and 220 | 191 and 189 |
| Presented, 1% low | 40.36 and 40.73 | 47.37 and 47.49 | 49.64 and 49.82 |
| Presented, 0.1% low | 30.73 and 32.78 | 31.79 and 31.91 | 42.85 and 43.99 |
| Engine, 1% low | 24.05 and 24.17 | 28.27 and 28.38 | 29.17 and 29.22 |
| Engine, 0.1% low | 19.83 and 20.65 | 20.92 and 21.05 | 24.88 and 25.95 |

- The ten long ticks left with step two are 24.2 and 29.0 ms at most: the
  report does not name them; on the desktop and the Pi the ten or nine
  left are the ring-outs.

## 13. Step three, staged: the ring-out's render on the thread (2026-12-15; built since: section 14)

Asked by the owner on 2026-12-15 after section 12. 13.1 is read from the
code; 13.2 to 13.4 are a plan and have run nowhere.

### 13.1 What the ring-out does now

`Music_FadeOutStop` with DIV-0173's cut (`sound_st::CutStop`) calls
`sound::RingOutArm` in the logic: `music_seq::Stop`, and `pending` set.
The next `Sound_Tick` runs `sound::RingOutTick`: it reads the play and
write cursors, takes `start` (20 ms past the write cursor) and `size` (to
the end of that half, and the other half too when the play cursor is in the
same one: under two halves, 147,456 bytes), calls
`music_seq::RenderTail(tail, size)` and blends the result over the ring
from `start` (`RingBlend`). `RenderTail` renders pieces of 1,024 samples
from the stopped synth until a piece is all zero with no voice sounding and
no tail, or `size` is reached; the synth stays where that leaves it, and
`Music_Pump`'s next half goes on from there (step two begins that half at
`RenderTail`'s end).

The cost is that render: every sample of the notes' release and the echo,
0.4 to 0.8 s of them, in one tick.

### 13.2 The plan

**The tail is made ahead, between the stop and the tick.** The stop is in
the logic; the tick that asks for the tail is the wait's first spin after
it, with the frame's draw between. Nothing about the tail depends on the
cursor but how much of it is taken.

1. **At `RingOutArm`, after `Stop`: a job of a new kind.** From copies of
   the stopped synth and of DIV-0250's tail, the thread runs `RenderTail`'s
   own loop for the most the tick can ask (two halves) into a buffer of its
   own, and keeps the count rendered, `T`. The seam's synth is not stepped,
   as in step one.
2. **`RingOutTick` does not wait.** While the job is not done it leaves
   `pending` set and returns; a later spin reads the cursors again. `start`
   is taken from the cursor at the spin that blends, so the 20 ms of room
   is as it is now. (The stop's sound waits those few milliseconds more:
   the song plays on under the fade for them, as it does now until the
   next tick.)
3. **At the take, `size` is known.** The bytes are the job's first `size`.
   For the synth there are two cases:
   - **The tail ended inside `size`** (`T` at most `size`): the job's
     copies are the seam's synths from here on (step one's exchange). The
     in-place loop would have rendered the same pieces and stopped at the
     same one.
   - **The tail is longer than `size`**: the seam's synth must stand at
     `size`, and the job's copies stand at `T`. The seam is then **owed
     `size` bytes**: step two's state, with nothing to write. The next job
     renders those `size` bytes again from a second pair of copies taken
     at the stop, unheard, then the half after; `Settle` takes the copies
     it leaves. Every reader already calls `Settle`.
4. **What throws the job away**: all that throws a half away (`Begin`,
   `Release`, `FastForward`, a `Decode`). A start in the frame of the stop
   (a battle's start) does so before any tick: the seam's synth was never
   touched, so DIV-0250's test in `Begin` reads what it read before.
5. **`BOF3X_MUSIC_THREAD`**: `0` and `half` render the tail in the tick, as
   now; a new value for steps one and two alone, to compare; `check`
   renders the tail again in the tick from a third pair of copies and
   compares the `size` bytes, the count and the tail's flags.

**Where it could differ from the tail rendered in place, and must not.**
The job renders whole pieces of 1,024 samples; the in-place loop's last
piece is a part of one when `size` is no multiple of 4,096 bytes. The
first `size` bytes are the same only if a synth's `Render` of 1,024
samples begins with what its `Render` of fewer gives, and DIV-0250's tail
is switched off only at a piece's end. Both are read from the code as
true and are **not measured**: the self-test's new case and `check` are
what establish it. If it does not hold, the job renders its last piece as
the in-place loop would for each of the sizes the tick can ask, which is
not one size: then the plan is the "owed" case always (the job's bytes
are not used past the last whole piece and the rest is rendered in the
tick, at most one piece).

### 13.3 The run-out

`Begin`'s `StopAndRunOut` (DIV-0250, the last song stopped in an earlier
frame) steps the chip until its voices are silent, at most ten seconds of
samples, on the game's thread. Seen once on the Pi at 33.8 ms, and at 1.0
ms at most on the desktop. **Measure before designing:**

- which stop it follows. After a ring-out whose tail ended (13.2's first
  case) the synth already stands at silence and the run-out has nothing to
  do; a stop with no ring-out (`Music_Stop`, a release) leaves the notes
  in the synth. The `D449` start line has the run-out's time; the line
  before it in the log names the stop.
- if it is worth a piece: the thread could run the stopped synth out
  after any stop (the same job, nothing written), and `Begin` take the
  copies when the job is done and the frame is a later one. What `Begin`
  decides from the run-out is only its log line.

Not part of step three unless the first measurement says the ring-out's
job does not already cover it.

### 13.4 Proof and steps

1. The self-test's case 9: a fourth run with the tail made ahead on the
   caller's thread, both cases of 13.2 step 3 (a `size` past the tail's
   end, and one inside it that is no multiple of 4,096). The same bytes as
   the run in place.
2. `BOF3X_MUSIC_THREAD=check` on `genmelFlier` and `balioAndSunder_2`
   (three and nine ring-outs on the desktop).
3. The desktop's timing as section 11.4's (9 long ticks before; the
   ring-outs' `D449` lines should be gone), then the Pi's as section 12's
   (10 before, 20.6 to 37.6 ms each). The Pi's is the number that matters.
4. Section 9's gates. The owner's ear at a cut: a scene change's stop, a
   battle's start, the inn.

## 14. Step three, as built (2026-12-15, branch `music/ring-out-thread`)

### 14.1 What was built

- **At the stop** (`sound::RingOutArm`, after `music_seq::Stop`):
  `music_seq::TailAhead` copies the stopped synths and the second thread
  runs `RenderTail`'s loop from the copies into its own buffer, for three
  halves at most.
- **The ring-out does not wait** (`sound::RingOutTick`): it reads the
  cursors, works out its `size`, and asks `music_seq::TailReady(size)`.
  If the thread has not rendered that much, the ring-out stays pending and
  asks on a later spin of the frame's wait, from the cursors as they then
  stand. It takes its bytes while the thread still renders past them (the
  thread is then told to stop).
- **`RenderTail` takes the job's bytes.** When the notes fell silent inside
  what was asked, the job's copies become the seam's synths. When they go
  on past it, which is every ring-out measured, the seam's synths are that
  many bytes behind: the thread renders the part again, written nowhere,
  and then the half after it (step two's job of a first part and a half;
  `Settle` is what any reader of the synth calls first).
- **A pump in between** (found by the first build, 14.2): a notification
  taken in the tick of the ring-out makes `Music_Pump` ask for a half
  between the stop and the ring-out. `Decode` gives it the first half of
  the same notes, and the ring-out takes on from there. If the ring-out
  then never comes, `Settle` renders that half on the game's thread to
  bring the synth to it (not seen on the routes).
- **Falls back to the render in place** when the mono setting changed,
  when the song ended inside the notes, or with no thread.
- **`BOF3X_MUSIC_THREAD=two`** (tooling) is steps one and two alone.
  `=check` also renders each ring-out's notes, and a pump's half of them,
  on the game's thread from second copies and compares.

### 14.2 The first build's fault

The first build made the notes for two halves and let only the ring-out
take them. `=check` was clean on both routes, and of nine ring-outs on
`balioAndSunder_2` seven were taken; but in one of two timing runs two
were rendered in place after all, at 26.5 and 13.4 ms (frames 1717 and
7873: `the pump 9.5, the ring-out 17.0`). The pump's notification had come
in the same tick, its `Decode` threw the job away, and both rendered on the
game's thread: worse than step two's 8.6 ms. Hence the pump's half from
the same notes, and three halves.

### 14.3 The same samples

- **Self-test, case 9, a fourth run**: the ring-outs' notes made ahead (on
  the caller's thread: none starts inside a self-test), one of 10,000
  bytes and one of nearly two halves after a pump's half. The same
  1,636,150 bytes as the run in place (the run is longer than section
  11's 1,257,508: the two ring-outs and the halves after them are new in
  all four runs).
- **`BOF3X_MUSIC_THREAD=check`**, Windows: `genmelFlier` 432 compared in
  five streams, `balioAndSunder_2` 1,015 in thirteen, none different,
  rc 0. They include the three and nine ring-outs.
- **Not reached anywhere: notes that fall silent inside what the ring-out
  asks.** Every ring-out of the self-test and of both routes was taken in
  part (`0 taken whole`). That branch has run nowhere.

### 14.4 The numbers (the desktop, section 11.4's method, `--no-front`)

`balioAndSunder_2`, two runs a side; step two's are section 11.4's:

| | step two | step three |
|---|---|---|
| `Sound_Tick` of 3 ms or more, passes | 9 and 9 | 0 and 0 |
| of 1 ms or more | 11 | 2 and 0 |
| The longest, ms | 8.6 | 1.2 and 0.7 |
| Pictures more than 20 ms late | 28 and 26 | 25 and 25 |
| of them the music's | 2 | 0 and 0 |
| Presented, 1% low | 53.00 and 53.11 | 52.93 and 53.13 |
| Presented, 0.1% low | 45.52 and 45.46 | 45.22 and 45.60 |
| Engine, 1% low | 29.63 and 29.67 | 29.64 and 29.66 |

- The thread rendered a ring-out's notes in 4.8 to 9.7 ms. `Music_Start`
  is as it was, 1.1 to 2.8 ms.
- `genmelFlier`: long ticks 3 before, 0 after; slow pictures 13 and 13.
- **On the desktop the lows did not move**, as section 11 expected: the
  ring-out made no slow picture there. The measure that matters is the
  Pi's ten ticks of 20.6 to 37.6 ms and the laptop's ten of up to 29.0
  (sections 12 and 12.1): rerun since, 14.6.
- Thirteen stops on the route made a job; nine ring-outs took one. The
  other four were thrown away with no ring-out asking (the same nine
  ring-outs as before; why those four have none was not looked at).

- **Gates** (section 9's): the hosted self-test with every shadow, the
  exe host and the moved base, each rc 0; the width, OS, TU, frame and
  ledger censuses; the i686 and x86-64 Windows builds; the Linux x86-64
  build in WSL with `linux_tree` and `fnptr_census`. Not run here:
  `ast_cast_census` (CI's), `=check` on the Linux build.

### 14.5 Not done

- **Not heard.** The ring-out is now written when the notes are ready,
  not in the tick after the stop: later by the thread's render (under
  10 ms here; it would be 20 to 40 ms on the Pi), from the cursors as
  they then stand. How many spins a ring-out waited was not counted.
- Android; the window in
  front.
- Section 13.3's run-out (33.8 ms once on the Pi): not measured, not
  touched.
- The branch of 14.3 that no run reached.

### 14.6 The Pi's and the laptop's reruns, and the wait they found (2026-12-15)

Both are **their sessions' reports**, on `be9bf96b`, by the methods of
sections 12 and 12.1; their logs (`~/bof3x-runs/mt3/` on the Pi,
`~/bof3x-runs/mr1215/` on the laptop) were not read here.

`balioAndSunder_2`, two runs a side, `=two` against step three:

| | Pi, `=two` | Pi, step three | laptop, `=two` | laptop, step three |
|---|---|---|---|---|
| Ring-out ticks | 10 and 10, 19.6 to 59.6 ms | 0 and 0 | 10 and 10, 8.3 to 29.0 ms | 0 and 0 |
| Other ticks of 3 ms or more | 1 and 3 | 2 and 1 (4.2 ms at most) | 1 and 0 | 0 and 0 |
| **Frame 1719's logic, ms** | 8.5 | **46.1 and 47.0** | 3.08 | **27.1 and 26.9** |
| **Frame 6653's logic, ms** | 13.9 | **33.0 and 32.3** | 5.19 | **15.7 and 15.8** |
| Presented, 1% low | 31.96 and 31.75 | 31.98 and 31.89 | 49.76 and 49.89 | 49.68 and 49.70 |
| Presented, 0.1% low | 18.33 and 18.42 | 18.20 and 18.27 | 43.85 and 44.47 | 42.46 and 42.88 |

- `=check`: the Pi 428 compared on `genmelFlier` and 1,493 on
  `balioAndSunder_2`, the laptop 429 on `genmelFlier`, none different. No
  ring-out was taken whole on either.
- **Step three had put a wait into two frames.** After a ring-out took its
  bytes, the thread rendered the same part again, unheard, to bring the
  seam's synth to it; or a pump's half had been taken and the ring-out had
  not come, and the game's thread rendered that half itself to the same
  end (the Pi's frame 1719: 73,728 bytes, 43 ms). The song released a frame
  or two after its stop met that in `Settle`, for a synth whose notes
  nobody would hear again. The desktop's thread was done by then, so its
  runs did not show it.

**The fix.**

- `TailAbandon`, at `Quiesce` and `Release`: what the thread still does for
  a cut song's notes is cancelled, and the synth stays where it stands.
  The next start runs the notes left out to silence, as DIV-0250 does for
  any song stopped in an earlier frame. Not in the frame of the stop
  itself, where the start keeps the notes as its tail.
- `Stop` of a song already stopped returns at once while the thread is
  owed such a part. `Music_Stop` at the end of the fade reaches it just
  before the release, and waited there first: with the release alone
  changed, no run-out was logged at any start, so the wait was still paid.
- A log line, `D449 Music_Release waited N ms for the second thread`, at 3
  ms or more: no line covered this wait.

**Proof.** Case 9 has a release right after a ring-out, with the second
stop between them: the next song's bytes are those of a run where no
ring-out was rendered (2,078,530 bytes, the same in all four runs).
`=check` on Windows: `genmelFlier` 430 in five streams, `balioAndSunder_2`
1,011 in thirteen, none different. Section 14.4's gates again, the same
result.

**What it costs, on the desktop** (two runs): the run-out is now real at
four starts, 8,379 to 16,758 samples, 1.1 to 2.2 ms of the start's frame
(frames 837, 1112, 2809 and 15398; 0.0 before). No `Sound_Tick` of 3 ms or
more; 31 and 31 slow pictures (24 and 23 the in-between's build, 6 and 7
the logic's, where 14.4's runs had 20 and 4); presented 1% low 52.71 and
52.58, 0.1% low 44.79 and 44.57, a little under 14.4's. At the Pi's rate
for a run-out (33.8 ms for 65,709 samples) those would be 4 to 9 ms there,
in place of the 19 and 38 ms added: an estimate, which the Pi's run bears
out.

**The Pi's run of the fix** (its session's report, `e9259ca6`, the method
of its last; logs in its `~/bof3x-runs/mt4/`, not read here),
`balioAndSunder_2`, two runs:

| Logic, ms | `=two` | before the fix | the fix |
|---|---|---|---|
| Frame 1719 | 8.5 | 46.1 and 47.0 | 16.6 and 14.8 |
| Frame 6653 | 13.9 | 33.0 and 32.3 | 20.9 and 21.2 |

- The 6 to 8 ms still over `=two` are the run-out, now in `Music_Start`:
  4.7 to 6.8 ms at seven starts, 8,379 to 11,907 samples. Those starts
  take 10.5 to 15.4 ms.
- No `Music_Release waited` line in three runs.
- `Sound_Tick` of 3 ms or more: 6 and 4, the longest 4.3 ms. Three of the
  ten are ring-outs, of 3.1 to 3.3 ms, where the first build had none.
- The thread's longest render of a ring-out's notes is 59.4 and 60.2 ms,
  where it was about 40; why was not looked at. None was taken whole.
- Presented 1% low 31.98 and 32.02, 0.1% low 18.33 and 18.37: as before.
- `=check`: 1,489 compared in 17 streams, none different.

**The laptop's run of the fix** (its session's report, `e9259ca6`, the
method of its last; logs in its `~/bof3x-runs/mf1215/`, not read here),
`balioAndSunder_2`, two runs:

| Logic, ms | `=two` | before the fix | the fix |
|---|---|---|---|
| Frame 1719 | 3.08 | 27.1 and 26.9 | 5.35 and 5.30 |
| Frame 6653 | 5.19 | 15.7 and 15.8 | 6.96 and 7.39 |

- No `Music_Release waited` line and no `Sound_Tick` of 3 ms or more. The
  run-outs at nine starts are 1.9 to 3.5 ms; track 077's at frame 21386 is
  11.8, as before step three.
- Presented 1% low 49.63 and 49.69, 0.1% low 43.06 and 43.81, where
  `=two` had 43.85 and 44.47. Slow pictures 199 and 201, where the first
  build had 188 and 194 and `=two` 189 and 188: about ten more, not looked
  into.
- `=check` on `genmelFlier`: 429 compared, none different.

**Section 13.3's run-out, as the Pi's session read it:** track 049's start
at frame 21386 runs out track 077, released 291 frames earlier (65,709
samples, 33.7 to 34.0 ms, with and without step three). Not touched.

### 14.7 A scratchy sound the owner heard, and the mix's clipping (2026-12-15)

The owner heard the sound go "scratchy" at times in one desktop run
(`balioAndSunder_2`, step three with the release's half of 14.6's fix),
less of it in the next two playthroughs, and one full drop-out that was
the wireless headset's, then near the end of its range. The owner takes
the headset to be a likely cause. That run was not recorded.

Two later runs were, with `BOF3X_MIX_PCM`, the thread on (14.6's build) and
off:

- **No harshness of the thread's.** The energy in the high frequencies has
  the same median in every song but for a few per cent. Aligned at their
  Plays, the songs that start from their top at frames 735, 837, 6269, 7873
  and 10932 are the same to within 0 to 10 per cent over their first 1.2 s,
  with the effects over them.
- **Clicks** (the strongest class of the search): 4 on, 1 off. Four of the
  five stand where the old buffer is cut as a new song starts: 37.1 s in
  both captures, 30.9 and 404.3 s only with the thread on. How loud such a
  cut is depends on where in the wave it falls. The last, 51.5 s, is 291 ms into a battle's song, where the
  battle's effects begin: likely an effect cut, not confirmed.
- **The mix clips, on and off alike:** 40 and 41 bursts in 12 minutes, up
  to 5.6 ms long, at the same moments (heaviest at 75 to 105 s, 210 to 213
  s and 493 to 510 s). Music and effects together pass the 16-bit range
  and `RenderLocked` cuts them off. Whether it can be heard, and whether
  the 2001 port's DirectSound or the PlayStation did the same there, is not
  measured. Nothing was changed for it.
- A capture of the mix cannot show a fault after it: the device, Windows,
  a headset.

**Closed the same day.** The owner made the crackling again by walking to
the far end of the house: it is the headset's connection. The clipping is
real and its own fault, D450: the effects and the songs played above the
PlayStation's levels. DIV-0264 gives them those, and the route no longer
clips.

### 14.8 The pictures still late on the desktop (a lead, not followed)

Of 14.4's 25 slow pictures 20 are the in-between's build, at nearly the
same frames in every run (215, 539, 737, 7874, 10933 and about a dozen
smaller), many one or two frames after a file load. The first use of new
textures is a guess. The owner wants it in a session of its own.

**Followed on 2026-12-16** ([`slow-presents.md`](slow-presents.md)): textures,
made and freed, at about 0.25 and 0.1 ms each in SDL's Direct3D 12 driver,
which these runs used. Fixed there by a patch of ours to SDL; Direct3D 11 and
Vulkan never had it.
