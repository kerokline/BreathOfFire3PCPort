// DIVERGENCE DIV-0087 (docs/music-seq-engine.md): a BGM track the importer's
// cache holds - <BOF3X_CACHE>\base\bgm\NNN.DAT and its bank
// base\bgm\bank\NAME.DAT (docs/seq-format.md) - is synthesised from the
// PlayStation's sequence by psx::MusicSynth (src/audio/) instead of decoded
// from the PC's MP3. The seam is five points in sound.cpp (Music_LoadFile,
// Music_Start, Music_Decode, Music_SetVolume, Music_Pump's gate) and
// Music_Release; the ring, its notifications, the pump and the fades are the
// MP3 path's, untouched. A track the cache lacks plays its MP3 whatever the
// switch. Armed after every module's self-test (BOF3X_MUSIC, BOF3X_CACHE);
// until then, and with no cache, nothing here is reached.
#pragma once

#include <cstddef>
#include <cstdint>

namespace music_seq {

// Music_LoadFile's seam, before the BGM names are formatted: when armed and
// the cache has base\bgm\NNN.DAT for `track`, reads it through the sound
// layer's file callees into a fresh Music_File (the old one freed, as the
// original does), sets Music_FileSize, Music_FileLoops (the song's loop flag)
// and Music_LoadedTrack, and returns true: the MP3 names are not tried.
// False, with nothing changed, otherwise.
bool LoadFile(unsigned track);

// DIVERGENCE DIV-0150: BOF3X_MUSIC=pc chose the PC's MP3s first: Music_LoadFile
// tries the MP3 names before LoadFile (the discs' songs then stand in for a
// track the install lacks). False under every other choice.
bool PcFirst();

// DIVERGENCE DIV-0150: Sound_LoadStream's kind-0 streams (the 11 recorded
// pieces) under a chosen source (BOF3X_MUSIC psx, psp or pc): true, with
// `out` the cache file to open, or empty for the install's SND\ (the caller
// formats the original's own name) - the first place in the source's order
// that has `name`, else the first choice's. False with no source chosen:
// dat_cache::SoundPath decides, as before.
bool StreamPath(const char* name, char* out, std::size_t cap);

// The file LoadFile would read for `track`, opened for its size and closed,
// nothing else read or changed: true and the size when the cache has it.
// The quicksave's SOUND check (a take made under another music source).
bool Probe(unsigned track, int* size);

// Music_LoadFile's MP3 path is about to free `file` (the old Music_File): if
// it held the cache song, that song is no longer the one loaded.
void Forget(const void* file);

// Music_Start's seam: true when (file, size) is the cache song LoadFile put in
// Music_File - Music_Play handing it on. Sound_LoadStream's streams and every
// MP3 are not.
bool IsSong(const void* file, unsigned size);

// Music_Start for the cache song, where the MP3 path opens its decoder: the
// song's bank put into the synth unless it is the one there (kept while songs
// share it, as the PSX keeps the SEP's VAB resident), the synth started, and
// the stream marked as the synth's from here on (Active).
void Begin();

// DIVERGENCE DIV-0250 (SongStartsQuiet): 1 through PatchBytes at Arm. The
// synth's clock is the ring's pump, so a stopped song's release tails and
// echo wait in the synth and would sound over the next song's first half
// second, whenever it starts; a PlayStation's SPU runs through the load and
// they end unheard. Begin then does one of two things with the last song:
//   - stopped in an earlier logic frame (Frame_Counter) than this start: the
//     chip is run, unheard, until its voices' envelopes are at 0 (at most
//     kRunOutMax samples) and the reverb emptied, before the bank and the new
//     song go in - the load's silence;
//   - stopped in this frame (a Music_Start over a playing song, or a stop
//     and a start in one frame: the battle's start, the fanfares): its tail
//     is kept, as on a PlayStation with no load between. The synth holding
//     it goes on as the tail's, with its own bank, and Decode mixes it under
//     the new song, which plays on a second synth, until its voices are off
//     and a second of it is silent (at most kRunOutMax samples).
extern std::uint8_t g_song_starts_quiet;
inline constexpr std::uint64_t kRunOutMax = 10 * 44100;

// The stream Music_Start last started is the synth's (until Music_Release or
// the next Music_Start of an MP3).
bool Active();

// Music_Decode for the synth: `size` bytes of 44,100 Hz 16-bit stereo. When a
// song that plays once has ended, the rest is zeros and Music_Finished is set,
// as the MP3 path does at its end of stream.
// After a call for half the ring (sound::kHalf, Music_CreateBuffer's and
// Music_Pump's), the half after it is rendered ahead on a second thread, from
// copies of the synth and of DIV-0250's tail, and the next such call hands it
// over: the pump's 4 to 6 ms of synthesis is off the game's thread
// (docs/music-thread-round.md). The seam's synth still stands where the
// ring's count says, and Begin, Stop, Release, FastForward and a Decode of
// another size or mono setting throw the half away and go on as before, so
// the ring is given the same samples (the self-test's case 9).
// BOF3X_MUSIC_THREAD (tooling): 0 renders every half in the call, as before |
// check renders each half both ways and stops the game on a difference.
void Decode(unsigned char* dst, int size);

// Step two of the same round (docs/music-thread-round.md section 10), with
// the thread on and not under BOF3X_MUSIC_THREAD=half.
//
// A stream's first half, for Music_CreateBuffer: DecodeFirst renders its first
// 4,096 samples into dst and zeros after them, where Decode rendered all
// 18,432 in the song's first frame (4 to 10 ms of the logic). The caller
// writes dst to the ring and calls FirstGo; the second thread then renders
// the rest, gives it to `write` (on that thread: the ring's bytes from
// `offset`), and goes on to the half after. The stream is the same samples;
// what the thread brings later than the cursor needs it is heard as the
// zeros. Until the rest is in the ring the seam's synths stand behind the
// ring's count, and every function here that reads or steps them waits for
// it first (Quiesce is that wait alone: before the ring is released).
// FirstShort: DecodeFirst would do so (a synth's stream, a thread);
// otherwise it is Decode.
using RingWrite = void (*)(void* ring, const unsigned char* bytes, unsigned offset, unsigned size);
bool FirstShort();
void DecodeFirst(unsigned char* dst, int size);
void FirstGo(void* ring, RingWrite write);
void Quiesce();
// Music_Pump, before it asks Decode for a half: false while the second thread
// still renders that half. The pump then asks again on a later spin of the
// frame's wait, where it waited 3 to 10 ms at a stream's first pump (which
// comes a frame after the start; the cursor needs 0.418 s to reach the half).
bool HalfReady();

// Step three (docs/music-thread-round.md section 13), with the thread on and
// not under BOF3X_MUSIC_THREAD=half or two. TailAhead, after the Stop of a
// song whose notes the ring-out will ask for: RenderTail's loop is begun on
// the second thread, from copies of the stopped synths, for the most a tick
// asks and a half Music_Pump may ask before it (three halves). TailReady is
// false until it has `size` bytes more than were taken: the ring-out then
// asks on a later spin, and takes its bytes while the thread still renders
// past them. A Decode of half the ring before the ring-out comes (a
// notification in its tick) is given the first half of the same notes.
// RenderTail takes the job's bytes - and its copies as
// the seam's synths when the notes ended inside what was asked; when they go
// on past it, the seam's synths stand that much behind until the thread has
// rendered the part again, unheard (the first half's state, above).
void TailAhead();
bool TailReady(unsigned size);

// The music's resume after a battle (DIV-0092, docs/music-seq-engine.md
// section 8). Fold: `heard`, a sample of the synth's stream since Begin, as
// the same point of the song inside its first pass and first loop: past the
// second loop-end jump the song repeats with the measured period (the jumps'
// spacing), so the position is taken back by whole periods. The synth's
// current song; while it is still the one playing.
std::uint32_t Fold(std::uint32_t heard);
// After Begin: the song advanced `frames` samples without a sample mixed
// (psx::MusicSynth::FastForward), so the stream Decode renders next is the
// one from the top at that sample - but for the reverb's return, which
// starts from nothing. False when the song ended on the way (a once-only
// song asked past its end); the caller then starts it again from the top.
bool FastForward(std::uint32_t frames);
// D447 (docs/known-defects.md): the same resume made ahead. While `track` is
// the synth's playing song: a synth of its own is brought to `frames` samples
// on a second thread (`now`: on this one, the self-test's), and the next
// FastForward(frames) of that song, bank and mono setting takes it in place
// of stepping the seam's synth there. Nothing when the track is not the
// synth's; a job not taken is dropped at the next.
// `heard` is the same point as the ring counts it, not folded: the kept
// state's method reads it.
//
// BOF3X_RESUME (tooling, to compare the methods; the log's D447 line names
// the one used): thread: the replay on the second thread, as above, which
// state also falls back to when no copy is at or before `heard` | forward:
// nothing is made ahead and FastForward steps the seam's synth in the song's
// first frame, as before D447 | state, the default (the owner, 2026-12-15):
// the PlayStation's way - Snapshot keeps a copy of the
// synth each time the ring is about to be given half a ring of it (the last
// four, with the ring's sample count), and Prepare copies the newest one at
// or before `heard` and renders, unheard, the samples between. What it
// plays next is what the song itself would have played from there, its
// reverb with it; it is in the pass it was in, not folded to the first.
void Prepare(unsigned track, std::uint32_t frames, std::uint32_t heard, bool now = false);
void Snapshot(std::uint32_t ring_samples);
// After Stop: the synth rendered into `dst` until no voice sounds and a
// piece of it is all zero, the rest of `size` bytes zeroed. The samples
// rendered. DIV-0173 as amended: a cut song's notes, for the ring.
std::uint32_t RenderTail(unsigned char* dst, unsigned size);

// What the game's thread spent in this file since the last TakeCost, in
// milliseconds: for the two log lines of docs/music-thread-round.md section
// 10 (a Sound_Tick of 3 ms or more, sound.cpp; a song's start, Music_Start).
// Measures only; nothing reads it to decide anything.
struct Cost {
    double file_ms = 0, song_ms = 0, bank_file_ms = 0;   // LoadFile: the song's file read | parsed and checked | its bank read and parsed, when it changed
    double begin_ms = 0, run_out_ms = 0, bank_ms = 0;    // Begin, all of it | DIV-0250's run-out in it | the bank into the synth, when it changed
    double resume_ms = 0;                                // FastForward, either way
    double snapshot_ms = 0;                              // Snapshot's copy
    double here_ms = 0;                                  // Decode rendering in the call
    std::uint32_t here_bytes = 0;
    const char* here_why = "";                           // why the last such Decode had no half made ahead
    double waited_ms = 0;                                // Decode waiting for the second thread's half
    double settle_ms = 0;                                // waiting for the rest of a stream's first half
    double copy_ms = 0;                                  // the synth copied for the next half
    double drop_ms = 0;                                  // waiting for the thread to leave a half thrown away
    double tail_ms = 0;                                  // RenderTail, all of it (its Decodes are in here_ms too)
};
Cost TakeCost();

// Music_SetVolume for the synth's stream: the game's 0..127 as DirectSound
// hundredths of a decibel by libsnd's sequence-volume law - the volume
// truncated toward zero, below 1 taken as 1 (_SsVmSetSeqVol), above 127 as
// 127; amplitude (v / 127)^2, i.e. 4000 * log10(v / 127), rounded.
std::int32_t Level(float volume);

// Music_Stop: the synth's song stopped (SsSepStop) with the buffer; the
// stream stays the synth's until it is released.
void Stop();

// Music_Release tearing the stream down: the synth stopped, the stream no
// longer the synth's. The bank stays loaded.
void Release();

// After every module's self-test: reads BOF3X_MUSIC (unset or seq: the cache's
// song when it has one; mp3: the PC's file always; DIV-0150's psx, psp, pc:
// that source first - the PlayStation's then the PSP's then the PC's, the
// PSP's then the PlayStation's then the PC's, the PC's then the PlayStation's
// then the PSP's - for the songs and the 11 streams; anything else is fatal) and
// BOF3X_CACHE (unset: no cache; not a directory, or too long for the file
// layer: fatal; a directory without base\bgm: one log line, no cache).
void Arm();

// BOF3X_SHADOW=sound: the seam driven through Music_LoadFile, Music_Start,
// Music_Decode and Music_SetVolume on a synthetic song and bank made here, with
// the file layer, the heap and the DirectSound buffer stood in for; compared
// sample for sample against one MusicSynth::Render. Everything put back.
void SelfTest();

}  // namespace music_seq
