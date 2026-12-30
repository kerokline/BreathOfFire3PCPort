// DIV-0087: the cache's songs through psx::MusicSynth (music_seq.h,
// docs/music-seq-engine.md). Ours entirely: no byte of Capcom's here, and no
// byte of game data - the self-test builds its own song and bank.
#include "game/music_seq.h"

#include <filesystem>
#include <fstream>
#include <new>
#include <system_error>

#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "audio/seq.h"
#include "audio/song.h"
#include "bof3/symbols.gen.h"
#include "common/cache_manifest.h"
#include "game/dat_cache.h"
#include "game/music_resume.h"
#include "game/sound_callees.h"
#include "game/sound_sp.h"
#include "hook/detour.h"
#include "hook/log.h"
#include "hook/memory_refused.h"
#include "os/event.h"
#include "os/os.h"
#include "os/thread.h"

namespace music_seq {
namespace {

using sound::g;

// The options screen's Sound row (Stereo 0 / Mono 1): ConfigScreen_Rows
// 0x461070 flips it, task 0 at 0x4FCF.. zeroes it (symbols.toml; docs/
// config-screen.md section 1, row 3). The PC's driver never reads it; on the
// PSX the same row calls SsSetMono / SsSetStereo (libsnd-reading.md 8).
// kSoundMono: now Config_SoundMono (symbols.toml).

// The CRT's fopen takes a path of up to MAX_PATH - 1 characters. File_Open
// (0x5A7380, ours in file_io.cpp) retries a failed open with File_CdRoot in
// front in a 0x50-byte buffer; it skips that retry for a path that would not
// fit (DIV-0087), so a cache path may be as long as fopen allows.
constexpr std::size_t kPathMax = bof3::os::kMaxPath - 1;
// The longest path built: <root>\base\bgm\bank\ + a 15-character bank name +
// .DAT (a song's, <root>\base\bgm\ + ten digits + .DAT, is shorter).
constexpr std::size_t kLongestTail = sizeof "\\base\\bgm\\bank\\" - 1 + 15 + sizeof ".DAT" - 1;
constexpr std::size_t kRootMax = kPathMax - kLongestTail;
// Decode renders in pieces of this many frames and looks for a once-only
// song's end after each; 0x12000 bytes is 18 of them.
constexpr int kPiece = 1024;

bool FileExists(const char* path) {
    return bof3::os::IsFile(path);
}

struct State {
    unsigned char armed = 0;       // BOF3X_MUSIC seq and a cache with base\bgm (or a named layer's bgm)
    char root[kRootMax + 1] = {};  // BOF3X_CACHE, no trailing separator
    // The bgm directories a song is looked for in, the first first; a song's
    // bank is its own directory's bank\. DIV-0109: with no source chosen, the
    // bgm directories of the layers BOF3X_OPT names that have one
    // (<root>\opt\<layer>\bgm), the last named first, then base\bgm.
    // DIV-0150: with one chosen, the chosen disc's songs, then the other's.
    std::vector<std::string> dirs;
    // DIV-0150: the source BOF3X_MUSIC chose - 0 none (seq, or unset: the order
    // above), 'x' the PlayStation's, 'p' the PSP's, 'c' the PC's MP3s first.
    char source = 0;
    // DIV-0150: under a chosen source, where Sound_LoadStream's 11 kind-0
    // streams are looked for, the first first: a cache directory, or "" for
    // the install's SND\ (the original's own name).
    std::vector<std::string> stream_dirs;
    bool (*exists)(const char*) = FileExists;
    // The cache song LoadFile put in Music_File (nullptr: Music_File is not one).
    const void* song_file = nullptr;
    unsigned song_size = 0;
    unsigned track = 0;
    bool active = false;           // the stream Music_Start began is the synth's
    psx::Song* song = nullptr;     // the song LoadFile parsed
    psx::Bank* bank = nullptr;     // the bank it wants, parsed
    std::string bank_path;         // the file `bank` was read from ("" none): a layer's bank may share a base bank's name
    std::string song_from;         // where the song came from, for the log (base\bgm or opt\<layer>\bgm)
    std::string synth_bank;        // the bank file the synth holds ("" none)
    psx::MusicSynth* synth = nullptr;
    // DIV-0250. The frame of the stop that ended the synth's playing song
    // (stop_seen: there was one since the last Begin). The second synth and
    // the bank file it holds: made at the first tail kept; the two change
    // places at each. tail_on: Decode mixes `tail` under the song; tail_run
    // the samples mixed, tail_quiet the run of zero samples at its end.
    std::uint32_t stop_frame = 0;
    bool stop_seen = false;
    psx::MusicSynth* tail = nullptr;
    std::string tail_bank;
    bool tail_on = false;
    std::uint64_t tail_run = 0;
    std::uint64_t tail_quiet = 0;
};
State g_s;

// The cache file being parsed, for the abort's message (nullptr: none).
const char* g_parsing = nullptr;

void MusicAbort(const char* message) {
    if (g_parsing) bof3::Fatal("DIV-0087: %s: %s", g_parsing, message);
    bof3::Fatal("DIV-0087: %s", message);
}
void SpuAbort(const char* message) { bof3::Fatal("DIV-0087: SPU model: %s", message); }

void Objects() {
    if (g_s.synth) return;
    psx::SetMusicAbortHook(MusicAbort);
    psx::SetSpuAbortHook(SpuAbort);
    g_s.song = new psx::Song;
    g_s.bank = new psx::Bank;
    g_s.synth = new psx::MusicSynth;
}

bool Mono() { return *Wide(const volatile unsigned char*, ::bof3::Img(Config_SoundMono_addr)) != 0; }

// The whole of `path` through the sound layer's file callees into `out`
// (the bank; the song is read in LoadFile as the original reads an MP3).
void ReadBank(const char* path, std::vector<std::uint8_t>* out) {
    const int handle = g.file_open(path, 0, 0);
    if (handle == -1) bof3::Fatal("DIV-0087: %s is there but does not open", path);
    const int size = g.file_size(handle);
    if (size <= 0) bof3::Fatal("DIV-0087: %s has %d bytes", path, size);
    try {
        out->resize(static_cast<std::size_t>(size));
    } catch (const std::bad_alloc&) {
        g.file_close(handle);
        throw;
    }
    const unsigned got = g.file_read(handle, out->data(), static_cast<unsigned>(size));
    g.file_close(handle);
    if (got != static_cast<unsigned>(size)) bof3::Fatal("DIV-0087: %s: read %u of %d bytes", path, got, size);
}

// What a song file must be beyond its format (song.cpp): the song its name
// says, and a bank name that is a file name.
void CheckSong(const char* path, unsigned track, const psx::Song& song) {
    if (song.number != track) bof3::Fatal("DIV-0087: %s holds song %u", path, song.number);
    for (const char c : song.bank)
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
            bof3::Fatal("DIV-0087: %s names bank \"%s\"", path, song.bank.c_str());
}

// `bytes` (from `path`) parsed into `out`: the format, then what the synth
// refuses, then the name the song asked for. Any failure is fatal and names
// the file.
void ParseBank(const char* path, const std::vector<std::uint8_t>& bytes, const std::string& want, psx::Bank* out) {
    g_parsing = path;
    psx::LoadBank(bytes.data(), bytes.size(), out);
    psx::MusicSynth::CheckBank(*out);
    g_parsing = nullptr;
    if (out->name != want) bof3::Fatal("DIV-0087: %s is bank %s", path, out->name.c_str());
}

// The whole of `path` by Win32 (start-up only: the cache's check).
void ReadWhole(const char* path, std::vector<std::uint8_t>* out) {
    std::ifstream h(bof3::os::Path(path), std::ios::binary);
    if (!h) bof3::Fatal("DIV-0087: %s does not open", path);
    h.seekg(0, std::ios::end);
    const long long size = static_cast<long long>(h.tellg());
    // far above any song or bank (a bank's samples fit 0x6B6C0 bytes)
    constexpr long long kFileMax = 64ll << 20;
    if (!h || size <= 0 || size > kFileMax) bof3::Fatal("DIV-0087: %s has %lld bytes", path, size);
    h.seekg(0);
    out->resize(static_cast<std::size_t>(size));
    h.read(reinterpret_cast<char*>(out->data()), static_cast<std::streamsize>(size));
    if (static_cast<std::size_t>(h.gcount()) != out->size()) bof3::Fatal("DIV-0087: %s: read %lld of %zu bytes", path, static_cast<long long>(h.gcount()), out->size());
}

// Every song file the seam could be asked for in one bgm directory (base\bgm
// or a layer's, NNN.DAT, "%03u" of a track) parsed and checked as LoadFile
// checks it, and each bank they name once, from that directory's bank\: a
// damaged cache stops the game at start-up, naming the file, rather than at
// the scene change that first plays it. A track with no file is not an error
// - it plays the song under it, or its MP3.
void CheckCache(const char* dir) {
    char pattern[kPathMax + 1];
    std::snprintf(pattern, sizeof pattern, "%s\\*.DAT", dir);
    // A folder that is not there cannot be listed; one with no .DAT holds no song.
    std::error_code dir_ec;
    if (!std::filesystem::is_directory(bof3::os::Path(dir), dir_ec)) bof3::Fatal("DIV-0087: cannot list %s", pattern);
    std::vector<std::string> banks;
    std::vector<std::uint8_t> bytes;
    unsigned songs = 0;
    const std::size_t listed = bof3::os::WalkDirectory(pattern, [&](const bof3::os::DirEntry& found) {
        if (found.is_directory) return true;
        const char* name = found.name.c_str();
        std::size_t digits = 0;
        while (name[digits] >= '0' && name[digits] <= '9') ++digits;
        if (digits == 0 || digits > 9) return true;
        const unsigned track = static_cast<unsigned>(std::strtoul(name, nullptr, 10));
        char expect[16];
        std::snprintf(expect, sizeof expect, "%03u.DAT", track);
        if (!bof3::os::SameName(expect, name)) return true;  // not a name LoadFile builds
        char path[kPathMax + 1];
        std::snprintf(path, sizeof path, "%s\\%s", dir, expect);
        ReadWhole(path, &bytes);
        psx::Song song;
        g_parsing = path;
        psx::LoadSong(bytes.data(), bytes.size(), &song);
        g_parsing = nullptr;
        CheckSong(path, track, song);
        ++songs;
        bool seen = false;
        for (const std::string& b : banks) seen = seen || b == song.bank;
        if (seen) return true;
        char bank_path[kPathMax + 1];
        std::snprintf(bank_path, sizeof bank_path, "%s\\bank\\%s.DAT", dir, song.bank.c_str());
        if (!FileExists(bank_path)) bof3::Fatal("DIV-0087: %s wants %s, which is not there", path, bank_path);
        ReadWhole(bank_path, &bytes);
        psx::Bank bank;
        ParseBank(bank_path, bytes, song.bank, &bank);
        banks.push_back(song.bank);
        return true;
    });
    if (listed == 0) {
        bof3::Log("DIV-0087    %s holds no song", dir);
        return;
    }
    bof3::Log("DIV-0087    the cache checked: %s, %u songs and %u banks parse", dir, songs,
              static_cast<unsigned>(banks.size()));
}

}  // namespace

// The cache file for `track` into path and its directory into dir; false
// when the cache has none. State::dirs in order (DIV-0109, DIV-0150).
bool Find(unsigned track, char (&path)[kPathMax + 1], std::string& dir) {
    if (!g_s.armed) return false;
    for (const std::string& d : g_s.dirs) {
        std::snprintf(path, sizeof path, "%s\\%03u.DAT", d.c_str(), track);
        if (g_s.exists(path)) {
            dir = d;
            return true;
        }
    }
    dir.clear();
    return false;
}

bool Probe(unsigned track, int* size) {
    char path[kPathMax + 1];
    std::string dir;
    if (!Find(track, path, dir)) return false;
    const int handle = g.file_open(path, 0, 0);
    if (handle == -1) bof3::Fatal("DIV-0087: %s is there but does not open", path);
    *size = g.file_size(handle);
    g.file_close(handle);
    return true;
}

namespace {
Cost g_cost;
double MsSince(std::uint64_t t0) {
    return static_cast<double>(bof3::os::Counter() - t0) * 1000.0 / static_cast<double>(bof3::os::CounterFrequency());
}
}  // namespace

Cost TakeCost() {
    const Cost cost = g_cost;
    g_cost = Cost{};
    return cost;
}

namespace {
void SpareFree();

// `work` the song cannot play without: refused its memory (D451), it runs
// again once the copies this file keeps only to save time are given back;
// refused again, the game stops and says so. `work` may be run twice.
template <class Work> void Needed(const char* what, unsigned track, const Work& work) {
    try {
        bof3::memory_refused::Test("bank");
        bof3::memory_refused::Test("bank-twice");
        work();
        return;
    } catch (const std::bad_alloc&) {
    }
    bof3::memory_refused::Say("a song's data; tried again without the music's spare copies");
    SpareFree();
    try {
        bof3::memory_refused::Test("bank-twice");
        work();
    } catch (const std::bad_alloc&) {
        bof3::Fatal("The computer has no free memory for the music (%s of song %u). Close other programs and start the game again.",
                    what, track);
    }
}
}  // namespace

bool LoadFile(unsigned track) {
    if (!g_s.armed) return false;
    char path[kPathMax + 1];
    std::string dir;
    if (!Find(track, path, dir)) {
        bof3::Log("DIV-0087    track %03u: not in the cache, its MP3", track);
        return false;
    }
    Objects();
    const std::uint64_t t0 = bof3::os::Counter();
    const int handle = g.file_open(path, 0, 0);
    if (handle == -1) bof3::Fatal("DIV-0087: %s is there but does not open", path);
    // as the original's MP3: the old file freed once the new one has opened
    if (Music_File) g.free(Music_File);
    const int size = g.file_size(handle);
    if (size <= 0) bof3::Fatal("DIV-0087: %s has %d bytes", path, size);
    Music_FileSize = size;
    void* const file = g.malloc(static_cast<unsigned>(size));
    Music_File = file;
    const unsigned got = g.file_read(handle, file, static_cast<unsigned>(size));
    g.file_close(handle);
    if (got != static_cast<unsigned>(size)) bof3::Fatal("DIV-0087: %s: read %u of %d bytes", path, got, size);
    g_cost.file_ms += MsSince(t0);
    const std::uint64_t t1 = bof3::os::Counter();
    // Arm checked every song and bank of the cache; these are the same checks
    // again, for a cache changed while the game runs.
    g_parsing = path;
    Needed("the notes", track, [&] { psx::LoadSong(static_cast<const std::uint8_t*>(file), static_cast<std::size_t>(size), g_s.song); });
    g_parsing = nullptr;
    CheckSong(path, track, *g_s.song);
    g_cost.song_ms += MsSince(t1);
    const std::uint64_t t2 = bof3::os::Counter();
    // The song's bank from its own directory. A layer's bank may bear a base
    // bank's name (the PSP's are named as the PSX's), so the file, not the
    // name, says whether the bank held is the one wanted.
    std::snprintf(path, sizeof path, "%s\\bank\\%s.DAT", dir.c_str(), g_s.song->bank.c_str());
    if (g_s.bank_path != path) {
        if (!g_s.exists(path)) bof3::Fatal("DIV-0087: song %u wants %s, which is not there", track, path);
        g_s.bank_path.clear();
        Needed("the instruments", track, [&] {
            std::vector<std::uint8_t> bytes;
            ReadBank(path, &bytes);
            ParseBank(path, bytes, g_s.song->bank, g_s.bank);
        });
        g_s.bank_path = path;
        g_cost.bank_file_ms += MsSince(t2);
    }
    g_s.song_from = dir.substr(std::strlen(g_s.root) + 1);
    Music_FileLoops = static_cast<int>(g_s.song->flags & 1);
    Music_LoadedTrack = static_cast<int>(track);
    g_s.song_file = file;
    g_s.song_size = static_cast<unsigned>(size);
    g_s.track = track;
    return true;
}

void Forget(const void* file) {
    if (file && file == g_s.song_file) g_s.song_file = nullptr;
}

bool IsSong(const void* file, unsigned size) {
    return g_s.song_file && file == g_s.song_file && size == g_s.song_size;
}

std::uint8_t g_song_starts_quiet = 0;

namespace {
std::uint32_t g_stream = 0;   // Begin's count: which stream a kept state is of (D447, BOF3X_RESUME=state)
// Before a stop of the synth: the frame, when the stop ends a playing song.
void NoteStop() {
    if (!g_s.synth || !g_s.synth->Playing()) return;
    g_s.stop_frame = static_cast<std::uint32_t>(Frame_Counter);
    g_s.stop_seen = true;
}
}  // namespace

// --- The ring's next half, rendered ahead (docs/music-thread-round.md) --------
// Stepping the SPU's 24 voices for half the ring (18,432 samples) is 4 to 6 ms,
// and Music_Pump did it on the game's thread inside the frame's wait: with
// smooth motion on, a picture came late for it (166 of 203 slow pictures on
// one route). So when Decode has given a half of the ring's size, it copies
// the synth (and DIV-0250's tail, when one is mixed) and a second thread
// renders the half after it from the copies; the next Decode of that size and
// mono setting hands that half over and changes the copies for the seam's
// synths. The seam's own synth is never stepped by the thread, so it stands
// where the ring's count says (sound::g_ring.written) for every reader, as it
// did. Whatever changes what the next half would be - a start, a stop, a
// release, the ring-out, the resume, a Decode of another size or mono
// setting - throws the half away first (AheadDrop), and that Decode renders in
// place, as before. A copy renders what its original renders (D447's oracle),
// so the ring is given the same samples either way; the self-test compares
// the two.
// BOF3X_MUSIC_THREAD (tooling): 0, every half rendered in place; check, each
// half made ahead is also rendered on the game's thread, from a second copy
// taken with the first, and the game stops if the two are not the same bytes
// (the proof on the thread itself: the self-tests run where none starts, and
// two runs' WAV dumps differ by the pump's timing whatever the build).
namespace {
// What a half is rendered with: the song's synth and DIV-0250's tail under it.
struct Mix {
    psx::MusicSynth* synth;
    psx::MusicSynth* tail;
    bool tail_on;
    std::uint64_t tail_run, tail_quiet;
};

// `size` bytes into dst from `m`, in pieces of kPiece frames through `piece`
// and `tail_piece` (the caller's: one pair a thread). True when a once-only
// song ended: the rest is zeros. `cancel` set ends it early, the result then
// worth nothing.
bool RenderMix(Mix& m, bool mono, std::int16_t* piece, std::int16_t* tail_piece, unsigned char* dst, int size,
               const std::atomic<bool>* cancel) {
    m.synth->SetMono(mono);
    const int frames = size / 4;
    int done = 0;
    while (done < frames) {
        if (cancel && cancel->load()) return false;
        const int n = frames - done < kPiece ? frames - done : kPiece;
        m.synth->Render(piece, n);
        if (m.tail_on) {
            // DIV-0250: the last song's tail, from its own synth, under this one
            m.tail->SetMono(mono);
            m.tail->Render(tail_piece, n);
            for (int i = 0; i < 2 * n; ++i) {
                if (tail_piece[i] == 0) {
                    ++m.tail_quiet;
                    continue;
                }
                m.tail_quiet = 0;
                const int sum = piece[i] + tail_piece[i];
                piece[i] = static_cast<std::int16_t>(sum > 32767 ? 32767 : sum < -32768 ? -32768 : sum);
            }
            m.tail_run += static_cast<std::uint64_t>(n);
            // off: no voice sounds and a second (2 x 44,100 values) of it was zero - past any echo of the reverb
            if ((!m.tail->Sounding() && m.tail_quiet >= 2 * 44100) || m.tail_run >= kRunOutMax) m.tail_on = false;
        }
        std::memcpy(dst + static_cast<std::size_t>(done) * 4, piece, static_cast<std::size_t>(n) * 4);
        done += n;
        if (m.synth->Ended()) break;
    }
    std::memset(dst + static_cast<std::size_t>(done) * 4, 0, static_cast<std::size_t>(size - done * 4));
    return m.synth->Ended();
}

struct Ahead {
    bool on = false;                   // Arm sets it, after the self-tests; the self-test for its own case
    bool on_caller = false;            // the self-test's: the half is rendered in AheadKick, on the caller's thread
    bool no_thread = false;            // the thread could not be made: every half in place from then on
    bool check = false;                // BOF3X_MUSIC_THREAD=check
    Mix check_mix = {};                // its copies, taken with the job's
    std::uint32_t checked = 0;         // halves compared, since the last line
    bof3::os::Thread thread = nullptr;
    bof3::os::Event go = nullptr;      // auto-reset: a job waits
    bof3::os::Event done = nullptr;    // manual-reset: the thread holds no job
    std::atomic<bool> cancel{false};
    // The job. The game's thread writes these only while `done` is set.
    bool live = false;                 // `half` holds the next half, or will
    Mix mix = {};                      // the copies (ours, kept between jobs) and the tail's counts
    bool mono = false;
    int size = 0;
    bool finished = false;             // RenderMix's answer
    double ms = 0.0;                   // what the render took
    // For the log, since the last line.
    unsigned track = 0;                // Begin's
    std::uint32_t made = 0, taken = 0, thrown = 0;
    double ms_sum = 0.0, ms_max = 0.0, waited_max = 0.0, copy_max = 0.0;
    const char* by = nullptr;          // what last threw a half away or stood in one's way, until the next is begun: the long tick's line
    // Step two (docs/music-thread-round.md section 10).
    bool step2 = false;                // Arm sets it with `on` (BOF3X_MUSIC_THREAD=half: not); the self-test for its own case
    // The rest of a stream's first half: DecodeFirst renders kFirstBytes of it
    // in the call, and the job renders the `pre` bytes after them before its
    // half, writes them to the ring itself and leaves copies of the synths as
    // they then stand in `mid`. Until Settle has taken those, the seam's
    // synths stand `pre` bytes behind the ring's count (`pre_owed`).
    int pre = 0;
    unsigned pre_at = 0;               // their place in the ring
    bool pre_owed = false;
    bool pre_waits = false;            // the job is made and not begun: FirstGo begins it
    bool pre_finished = false;         // RenderMix's answer for them: no half follows
    bool mid_tail = false;             // the tail was on when the job was made: `mid` holds a copy of it
    Mix mid = {};
    bof3::os::Event pre_done = nullptr;   // manual-reset: the `pre` bytes are in the ring and `mid` is made
    void* ring = nullptr;              // FirstGo's
    RingWrite write = nullptr;
    double pre_ms = 0.0;               // what they took; the longest, since the last line
    double pre_ms_max = 0.0;
    std::uint32_t firsts = 0;          // first halves given so, since the last line
    // Step three: a stopped song's notes for the ring-out (RenderTail), made
    // between the stop and the tick that asks for them. The job runs
    // RenderTail's loop from the copies into g_ahead_tailbuf, for three
    // halves: the most a tick asks is under two, after a half Music_Pump may
    // ask first (a notification in the tick of the ring-out; `tail_used`).
    // `tail_prog` is how far it is; the takers need only their own bytes.
    bool step3 = false;                // Arm sets it with `step2` (BOF3X_MUSIC_THREAD=two: not); the self-test for its own case
    bool tail_job = false;             // the job the thread holds is this kind
    bool tail_live = false;            // g_ahead_tailbuf holds the notes, or will
    unsigned tail_T = 0;               // the bytes rendered, once the job is done
    bool tail_ended = false;           // it ended at the notes' silence, not at its size or a cancel
    std::atomic<unsigned> tail_prog{0};
    unsigned tail_used = 0;            // bytes of it Decode gave the pump: the seam's synths stand that far behind
    std::atomic<int> tail_fin{-1};     // the byte where the song ended in them, or -1 (a stopped song does not: then in place)
    double tail_ms = 0.0, tail_ms_max = 0.0;
    std::uint32_t tails = 0, tails_whole = 0, tails_part = 0;   // made | taken with the synths | taken in part, the seam owed
    std::uint32_t all_tails_whole = 0, all_tails_part = 0;      // since the start: the self-test reads them
    std::uint32_t all_abandoned = 0;   // TailAbandon's, the same
    std::uint32_t all_taken = 0, all_thrown = 0;   // since the start: the self-test reads them
};
Ahead g_ahead;
// The thread's own: the game's thread reads `g_ahead_half` only while `done` is set.
unsigned char g_ahead_half[sound::kHalf];
unsigned char g_ahead_pre[3 * sound::kHalf];       // a first half's rest, or a ring-out's part rendered again unheard
unsigned char g_ahead_tailbuf[3 * sound::kHalf];
// The part of a stream's first half rendered in Music_Start's frame: 4,096
// samples, 93 ms of sound and a quarter of the half's 4 to 10 ms. The thread
// has that long to render and write the rest (it took 4 to 10 ms for a whole
// half on the desktop); what comes late is heard as the zeros written first.
constexpr int kFirstBytes = 4 * kPiece * 4;
std::int16_t g_ahead_piece[2 * kPiece], g_ahead_tail_piece[2 * kPiece];
// The game's thread's own. Statics, not locals (docs/known-defects.md D444):
// two pieces on the stack were 8 KB of the 16 KB a task's slice or the loop's
// room holds. Nothing is held in them between two calls.
std::int16_t g_piece[2 * kPiece], g_tail_piece[2 * kPiece];
unsigned char g_check_half[3 * sound::kHalf];

// RenderTail's loop on `m`: pieces of kPiece frames until one is all zero
// with no voice sounding and no tail, or `size` bytes. The bytes rendered;
// `fin` is given the byte where the song ended, if it did; `prog` the bytes
// so far, after each piece; `ended` whether the loop ended at the silence.
unsigned TailLoop(Mix& m, bool mono, std::int16_t* piece, std::int16_t* tail_piece, unsigned char* dst, unsigned size,
                  const std::atomic<bool>* cancel, std::atomic<int>* fin, std::atomic<unsigned>* prog = nullptr, bool* ended = nullptr) {
    unsigned done = 0;
    if (ended) *ended = false;
    while (done < size) {
        if (cancel && cancel->load()) break;
        const unsigned n = size - done < kPiece * 4u ? size - done : kPiece * 4u;
        if (RenderMix(m, mono, piece, tail_piece, dst + done, static_cast<int>(n), nullptr) && fin->load() < 0)
            fin->store(static_cast<int>(done));
        bool zero = true;
        for (unsigned i = 0; i < n && zero; ++i) zero = dst[done + i] == 0;
        done += n;
        if (prog) prog->store(done);
        if (zero && !m.synth->Sounding() && !m.tail_on) {
            if (ended) *ended = true;
            break;
        }
    }
    return done;
}

void AheadRun() {
    Ahead& a = g_ahead;
    std::uint64_t t0 = bof3::os::Counter();
    if (a.tail_job) {
        a.tail_T = TailLoop(a.mix, a.mono, g_ahead_piece, g_ahead_tail_piece, g_ahead_tailbuf, sizeof g_ahead_tailbuf,
                            &a.cancel, &a.tail_fin, &a.tail_prog, &a.tail_ended);
        a.tail_ms = MsSince(t0);
        return;
    }
    if (a.pre != 0) {
        // not cancelled when the bytes are the stream's own, owed to the ring; a ring-out's part, unheard, is (TailAbandon)
        a.pre_finished = RenderMix(a.mix, a.mono, g_ahead_piece, g_ahead_tail_piece, g_ahead_pre, a.pre, a.write ? nullptr : &a.cancel);
        if (a.write) a.write(a.ring, g_ahead_pre, a.pre_at, static_cast<unsigned>(a.pre));   // none: a ring-out's part, unheard
        *a.mid.synth = *a.mix.synth;
        if (a.mid_tail) *a.mid.tail = *a.mix.tail;
        a.mid.tail_on = a.mix.tail_on;
        a.mid.tail_run = a.mix.tail_run;
        a.mid.tail_quiet = a.mix.tail_quiet;
        a.pre_ms = MsSince(t0);
        if (!a.on_caller) bof3::os::EventSet(a.pre_done);
        if (a.pre_finished) {
            a.finished = true;
            a.ms = 0.0;
            return;
        }
        t0 = bof3::os::Counter();
    }
    a.finished = RenderMix(a.mix, a.mono, g_ahead_piece, g_ahead_tail_piece, g_ahead_half, a.size, &a.cancel);
    a.ms = MsSince(t0);
}

void AheadThread(void*) {
    for (;;) {
        bof3::os::EventWait(g_ahead.go, bof3::os::kWaitForever);
        AheadRun();
        bof3::os::EventSet(g_ahead.done);
    }
}

// The rest of the stream's first half, when a job still owes it: waited for,
// and the copies it left are the seam's synths from here on, which then stand
// where the ring's count says. First in everything that reads or steps them.
void TailStop();
void Settle(bool taker = false) {
    Ahead& a = g_ahead;
    if (!taker && a.tail_live && a.tail_used != 0) {
        // Decode gave the pump a half of a ring-out's notes and the ring-out has not come for the rest: the seam's
        // synths are brought to that half here, as the pump's Decode in place would have left them.
        TailStop();
        const unsigned used = a.tail_used;
        a.tail_live = false;
        a.tail_used = 0;
        ++a.thrown;
        ++a.all_thrown;
        const std::uint64_t t0 = bof3::os::Counter();
        Mix m = {g_s.synth, g_s.tail, g_s.tail_on, g_s.tail_run, g_s.tail_quiet};
        for (unsigned at = 0; at < used; at += sound::kHalf)
            RenderMix(m, a.mono, g_piece, g_tail_piece, g_ahead_pre, static_cast<int>(sound::kHalf), nullptr);
        g_s.tail_on = m.tail_on;
        g_s.tail_run = m.tail_run;
        g_s.tail_quiet = m.tail_quiet;
        g_cost.here_ms += MsSince(t0);
        g_cost.here_bytes += used;
        g_cost.here_why = "a ring-out's notes given to the pump and not to the ring-out";
    }
    if (!a.pre_owed) return;
    if (a.pre_waits) bof3::Fatal("DIV-0087: the rest of a stream's first half was made and never begun (DecodeFirst without FirstGo)");
    const std::uint64_t t0 = bof3::os::Counter();
    if (a.thread && !a.on_caller) bof3::os::EventWait(a.pre_done, bof3::os::kWaitForever);
    g_cost.settle_ms += MsSince(t0);
    if (a.check) {
        // BOF3X_MUSIC_THREAD=check: the same bytes from the second copy, here
        const bool finished = RenderMix(a.check_mix, a.mono, g_piece, g_tail_piece, g_check_half, a.pre, nullptr);
        std::size_t at = 0;
        while (at < static_cast<std::size_t>(a.pre) && g_check_half[at] == g_ahead_pre[at]) ++at;
        if (at != static_cast<std::size_t>(a.pre) || finished != a.pre_finished || a.check_mix.tail_on != a.mid.tail_on ||
            a.check_mix.tail_run != a.mid.tail_run || a.check_mix.tail_quiet != a.mid.tail_quiet)
            bof3::Fatal("DIV-0087: BOF3X_MUSIC_THREAD=check: track %03u, the rest of the first half the second thread "
                        "rendered is not the one rendered here from the same state: first other byte %u of %d, the "
                        "song's end %d against %d, the tail on %d against %d",
                        a.track, static_cast<unsigned>(at), a.pre, a.pre_finished ? 1 : 0, finished ? 1 : 0,
                        a.mid.tail_on ? 1 : 0, a.check_mix.tail_on ? 1 : 0);
        ++a.checked;
    }
    std::swap(g_s.synth, a.mid.synth);
    if (a.mid_tail) std::swap(g_s.tail, a.mid.tail);
    g_s.tail_on = a.mid.tail_on;
    g_s.tail_run = a.mid.tail_run;
    g_s.tail_quiet = a.mid.tail_quiet;
    a.pre_owed = false;
    if (a.write) {
        ++a.firsts;
        if (a.pre_ms > a.pre_ms_max) a.pre_ms_max = a.pre_ms;
    }
    if (a.pre_finished) {
        // the song ended inside its first half: the job made no half after it
        if (a.thread && !a.on_caller) bof3::os::EventWait(a.done, bof3::os::kWaitForever);
        a.live = false;
        --a.made;
    }
}

// The thread told to leave the ring-out's notes where it is, and waited for.
void TailStop() {
    Ahead& a = g_ahead;
    a.cancel.store(true);
    if (a.thread && !a.on_caller) bof3::os::EventWait(a.done, bof3::os::kWaitForever);
    a.cancel.store(false);
}

// At a release, what the thread still does for a cut song's notes is dropped:
// the ring-out's job, or the part it took being rendered again, unheard, to
// bring the seam's synths to it. The synths stay where they stand, at the
// stop or a half before the ring-out's end. Nothing is heard of them again:
// the next start is in a later frame than the stop, and runs the notes left
// out to silence (Begin, DIV-0250). Settle waited for that part here, 24 ms
// of a frame on a slow machine (known-defects D449). In the frame of the
// stop itself the start keeps the notes as its tail: then nothing is dropped.
void TailAbandon() {
    Ahead& a = g_ahead;
    const bool part = a.pre_owed && !a.pre_waits && !a.write;
    if (!part && !a.tail_live) return;
    if (g_s.stop_seen && g_s.stop_frame == static_cast<std::uint32_t>(Frame_Counter)) return;
    const std::uint64_t t0 = bof3::os::Counter();
    TailStop();
    g_cost.drop_ms += MsSince(t0);
    a.pre_owed = false;
    a.live = a.tail_live = false;
    a.tail_used = 0;
    ++a.thrown;
    ++a.all_thrown;
    ++a.all_abandoned;
}

// The half made ahead, if any, thrown away: the thread holds no job from here
// on. Before anything that changes what the seam's synths render next. `by`
// names the caller for the log.
void AheadDrop(const char* by) {
    Settle();
    Ahead& a = g_ahead;
    a.by = by;
    if (!a.live && !a.tail_live) return;
    const std::uint64_t t0 = bof3::os::Counter();
    a.cancel.store(true);
    if (a.thread && !a.on_caller) bof3::os::EventWait(a.done, bof3::os::kWaitForever);
    a.cancel.store(false);
    g_cost.drop_ms += MsSince(t0);
    a.live = a.tail_live = false;
    ++a.thrown;
    ++a.all_thrown;
}

// The second thread, made at the first call. False where none starts: every
// half is then rendered in place.
bool AheadThreadUp() {
    Ahead& a = g_ahead;
    if (a.no_thread) return false;
    if (a.on_caller || a.thread) return true;
    a.go = bof3::os::EventCreate(false, false);
    a.done = bof3::os::EventCreate(true, true);
    a.pre_done = bof3::os::EventCreate(true, true);
    if (a.go && a.done && a.pre_done) a.thread = bof3::os::StartThread(AheadThread, nullptr);
    if (!a.thread) {
        a.no_thread = true;
        bof3::Log("DIV-0087    no second thread for the music's synthesis: every half is rendered on the game's");
        return false;
    }
    return true;
}

void AheadGo() {
    Ahead& a = g_ahead;
    if (a.on_caller) {
        AheadRun();
        return;
    }
    if (a.pre != 0) bof3::os::EventReset(a.pre_done);
    bof3::os::EventReset(a.done);
    bof3::os::EventSet(a.go);
}

// The job's copies of the seam's synths, and the check's.
void AheadCopy() {
    Ahead& a = g_ahead;
    bof3::memory_refused::Test("ahead");
    if (!a.mix.synth) a.mix.synth = new psx::MusicSynth;
    *a.mix.synth = *g_s.synth;
    if (g_s.tail_on) {
        if (!a.mix.tail) a.mix.tail = new psx::MusicSynth;
        *a.mix.tail = *g_s.tail;
    }
    a.mix.tail_on = g_s.tail_on;
    a.mix.tail_run = g_s.tail_run;
    a.mix.tail_quiet = g_s.tail_quiet;
    if (a.check) {
        if (!a.check_mix.synth) a.check_mix.synth = new psx::MusicSynth;
        *a.check_mix.synth = *g_s.synth;
        if (g_s.tail_on) {
            if (!a.check_mix.tail) a.check_mix.tail = new psx::MusicSynth;
            *a.check_mix.tail = *g_s.tail;
        }
        a.check_mix.tail_on = g_s.tail_on;
        a.check_mix.tail_run = g_s.tail_run;
        a.check_mix.tail_quiet = g_s.tail_quiet;
    }
}

// After Decode gave `size` bytes at `mono`: the half after it, begun. With
// `pre`, the job is the `pre` bytes that come first and then the half:
// DecodeFirst's, made and not begun (FirstGo); `unheard`, RenderTail's, the
// part of a ring-out the seam's synth is behind by, begun and written nowhere.
// False when no job was made: `pre` bytes are then the caller's to render.
bool AheadKick(int size, bool mono, int pre = 0, bool unheard = false) {
    Ahead& a = g_ahead;
    if (!a.on || size != static_cast<int>(sound::kHalf) || !g_s.active) return false;
    if (!AheadThreadUp()) return false;
    const std::uint64_t t0 = bof3::os::Counter();
    try {
        AheadCopy();
        if (pre != 0) {
            // The job copies `mix` into `mid` on the thread, where a refusal could not be answered: copied here
            // first, so that `mid` has the room and the thread's copy asks for none (D451).
            if (!a.mid.synth) a.mid.synth = new psx::MusicSynth;
            *a.mid.synth = *a.mix.synth;
            if (g_s.tail_on) {
                if (!a.mid.tail) a.mid.tail = new psx::MusicSynth;
                *a.mid.tail = *a.mix.tail;
            }
        }
    } catch (const std::bad_alloc&) {
        bof3::memory_refused::Say("a copy of the music's synth; this half is rendered on the game's thread");
        a.by = "no memory for the copies";
        return false;
    }
    a.tail_job = false;
    a.pre = pre;
    if (pre != 0) {
        a.mid_tail = g_s.tail_on;
        a.pre_at = static_cast<unsigned>(size - pre);
        a.pre_owed = true;
        a.pre_waits = !unheard;
        a.write = nullptr;
        a.ring = nullptr;
    }
    a.mono = mono;
    a.size = size;
    a.live = true;
    a.by = nullptr;
    ++a.made;
    const double copy = MsSince(t0);
    if (copy > a.copy_max) a.copy_max = copy;
    g_cost.copy_ms += copy;
    if (pre == 0 || unheard) AheadGo();
    return true;
}

// After Stop, when the ring-out will ask for the song's notes at the next
// tick (step three): RenderTail's loop begun on the second thread, from
// copies, for the most a tick can ask.
void TailKick() {
    Ahead& a = g_ahead;
    if (!a.on || !a.step3 || !g_s.active || !g_s.synth) return;
    AheadDrop("a stop");
    if (!AheadThreadUp()) return;
    const std::uint64_t t0 = bof3::os::Counter();
    try {
        AheadCopy();
    } catch (const std::bad_alloc&) {
        bof3::memory_refused::Say("a copy of the music's synth; a ring-out is rendered on the game's thread");
        return;
    }
    a.tail_job = true;
    a.pre = 0;
    a.mono = Mono();
    a.tail_T = 0;
    a.tail_fin.store(-1);
    a.tail_prog.store(0);
    a.tail_used = 0;
    a.tail_live = true;
    a.by = nullptr;
    ++a.tails;
    const double copy = MsSince(t0);
    if (copy > a.copy_max) a.copy_max = copy;
    g_cost.copy_ms += copy;
    AheadGo();
}

// BOF3X_MUSIC_THREAD=check: the half the thread made against the same half
// rendered here from the second copy. The game stops on a difference.
void AheadCheck() {
    Ahead& a = g_ahead;
    const bool finished = RenderMix(a.check_mix, a.mono, g_piece, g_tail_piece, g_check_half, a.size, nullptr);
    std::size_t at = 0;
    while (at < static_cast<std::size_t>(a.size) && g_check_half[at] == g_ahead_half[at]) ++at;
    if (at != static_cast<std::size_t>(a.size) || finished != a.finished || a.check_mix.tail_on != a.mix.tail_on ||
        a.check_mix.tail_run != a.mix.tail_run || a.check_mix.tail_quiet != a.mix.tail_quiet)
        bof3::Fatal("DIV-0087: BOF3X_MUSIC_THREAD=check: track %03u, a half the second thread rendered is not the half "
                    "rendered here from the same state: first other byte %u of %d, the song's end %d against %d, the "
                    "tail on %d against %d",
                    a.track, static_cast<unsigned>(at), a.size, a.finished ? 1 : 0, finished ? 1 : 0, a.mix.tail_on ? 1 : 0,
                    a.check_mix.tail_on ? 1 : 0);
    ++a.checked;
}

// One line for the stream that ends, when halves were made ahead for it.
void AheadLog() {
    Ahead& a = g_ahead;
    if (a.checked != 0)
        bof3::Log("DIV-0087    track %03u: BOF3X_MUSIC_THREAD=check: %u halves the second thread rendered were each the "
                  "bytes of the same half rendered on the game's thread",
                  a.track, static_cast<unsigned>(a.checked));
    a.checked = 0;
    if (a.made != 0)
        bof3::Log("DIV-0087    track %03u: %u halves of the ring rendered ahead on the second thread (%.1f ms each, %.1f at most; "
                  "%.2f ms at most to copy the synth), %u given to the ring, %u thrown away; the game's thread waited %.1f ms "
                  "at most for one; %u first halves had their rest from the thread (%.1f ms at most)",
                  a.track, static_cast<unsigned>(a.made), a.taken ? a.ms_sum / a.taken : 0.0, a.ms_max, a.copy_max,
                  static_cast<unsigned>(a.taken), static_cast<unsigned>(a.thrown), a.waited_max,
                  static_cast<unsigned>(a.firsts), a.pre_ms_max);
    if (a.tails != 0)
        bof3::Log("DIV-0087    track %03u: %u ring-outs had their notes rendered on the second thread (%.1f ms at most): %u "
                  "taken whole, %u in part",
                  a.track, static_cast<unsigned>(a.tails), a.tail_ms_max, static_cast<unsigned>(a.tails_whole),
                  static_cast<unsigned>(a.tails_part));
    a.made = a.taken = a.thrown = a.firsts = a.tails = a.tails_whole = a.tails_part = 0;
    a.ms_sum = a.ms_max = a.waited_max = a.copy_max = a.pre_ms_max = a.tail_ms_max = 0.0;
}
}  // namespace

namespace {
// DIV-0250's second synth is there, or could be made.
bool TailRoom() {
    try {
        bof3::memory_refused::Test("tail");
        if (!g_s.tail) g_s.tail = new psx::MusicSynth;
        return true;
    } catch (const std::bad_alloc&) {
        bof3::memory_refused::Say("a second synth; the last song's notes end unheard");
        return false;
    }
}
}  // namespace

void Begin() {
    Objects();
    AheadDrop("a start");
    g_ahead.track = g_s.track;
    ++g_stream;
    g_s.tail_on = false;
    const std::uint64_t t0 = bof3::os::Counter();
    if (g_song_starts_quiet) {
        // DIV-0250: before the bank changes under the old song's voices
        const std::uint32_t now = static_cast<std::uint32_t>(Frame_Counter);
        const bool same_frame = g_s.stop_seen && g_s.stop_frame == now;
        g_s.synth->Stop();
        if (same_frame && g_s.synth->Sounding() && TailRoom()) {
            // the tail kept: this synth goes on as the tail's, the song on the other
            std::swap(g_s.synth, g_s.tail);
            std::swap(g_s.synth_bank, g_s.tail_bank);
            g_s.synth->StopAndRunOut(kRunOutMax);  // what an older tail left in it
            g_s.tail_on = true;
            g_s.tail_run = 0;
            g_s.tail_quiet = 0;
            bof3::Log("DIV-0250    the last song stopped in this frame: its notes end under the new song");
        } else {
            const std::uint64_t ran = g_s.synth->StopAndRunOut(kRunOutMax);
            if (ran != 0 && g_s.stop_seen)
                bof3::Log("DIV-0250    the last song's notes ran out unheard: %u samples, %u frames after its stop%s",
                          static_cast<unsigned>(ran), static_cast<unsigned>(now - g_s.stop_frame),
                          ran >= kRunOutMax ? " (the limit: a voice still sounds)" : "");
            else if (ran != 0)
                bof3::Log("DIV-0250    the last song's notes ran out unheard: %u samples%s", static_cast<unsigned>(ran),
                          ran >= kRunOutMax ? " (the limit: a voice still sounds)" : "");
        }
    }
    g_s.stop_seen = false;
    g_cost.run_out_ms += MsSince(t0);
    if (g_s.synth_bank != g_s.bank_path) {
        const std::uint64_t t1 = bof3::os::Counter();
        Needed("the instruments", g_s.track, [] { g_s.synth->LoadBank(*g_s.bank); });
        g_s.synth_bank = g_s.bank_path;
        g_cost.bank_ms += MsSince(t1);
    }
    g_s.synth->SetMono(Mono());
    // At sequence volume 127 from the first tick: a ramp to 1 over one frame
    // (Play's crescendo, which then does nothing), then SsSepSetVol(127, 127).
    // The game's fades act on the DirectSound buffer (Level), not here: the
    // ring renders 0.4 to 0.8 s ahead of what is heard.
    Needed("the notes", g_s.track, [] { g_s.synth->Play(*g_s.song, 1, 1); });
    g_s.synth->SetVolume(sound_sp::SongVolume(), sound_sp::SongVolume());  // DIV-0264: 97
    g_s.active = true;
    g_cost.begin_ms += MsSince(t0);
    bof3::Log("DIV-0087    track %03u from the cache: %s\\%03u.DAT, bank %s, %s", g_s.track, g_s.song_from.c_str(),
              g_s.track, g_s.song->bank.c_str(), (g_s.song->flags & 1) ? "looping" : "once");
}

bool Active() { return g_s.active; }

bool FirstShort() {
    Ahead& a = g_ahead;
    return g_s.active && a.on && a.step2 && AheadThreadUp();
}

void DecodeFirst(unsigned char* dst, int size) {
    Ahead& a = g_ahead;
    if (size != static_cast<int>(sound::kHalf) || !FirstShort()) {
        Decode(dst, size);
        return;
    }
    AheadDrop("the first piece of a stream");
    const bool mono = Mono();
    const std::uint64_t t0 = bof3::os::Counter();
    Mix m = {g_s.synth, g_s.tail, g_s.tail_on, g_s.tail_run, g_s.tail_quiet};
    const bool finished = RenderMix(m, mono, g_piece, g_tail_piece, dst, kFirstBytes, nullptr);
    g_s.tail_on = m.tail_on;
    g_s.tail_run = m.tail_run;
    g_s.tail_quiet = m.tail_quiet;
    std::memset(dst + kFirstBytes, 0, static_cast<std::size_t>(size - kFirstBytes));
    g_cost.here_ms += MsSince(t0);
    g_cost.here_bytes += static_cast<std::uint32_t>(kFirstBytes);
    g_cost.here_why = a.by;
    if (finished) {
        Music_Finished = 1;
        return;
    }
    if (AheadKick(size, mono, size - kFirstBytes)) return;
    // No job (D451): the rest here, as Decode renders a half.
    const std::uint64_t t1 = bof3::os::Counter();
    m = {g_s.synth, g_s.tail, g_s.tail_on, g_s.tail_run, g_s.tail_quiet};
    const bool ended = RenderMix(m, mono, g_piece, g_tail_piece, dst + kFirstBytes, size - kFirstBytes, nullptr);
    g_s.tail_on = m.tail_on;
    g_s.tail_run = m.tail_run;
    g_s.tail_quiet = m.tail_quiet;
    g_cost.here_ms += MsSince(t1);
    g_cost.here_bytes += static_cast<std::uint32_t>(size - kFirstBytes);
    g_cost.here_why = a.by;
    if (ended) Music_Finished = 1;
}

void TailAhead() { TailKick(); }

namespace {
// The ring-out's job has `size` bytes more than were taken, or is done.
bool TailHas(unsigned size) {
    Ahead& a = g_ahead;
    if (a.on_caller || !a.thread) return true;
    return a.tail_prog.load() >= a.tail_used + size || bof3::os::EventWait(a.done, 0) == bof3::os::WaitResult::Signalled;
}
}  // namespace

bool TailReady(unsigned size) { return !g_ahead.tail_live || TailHas(size); }

void FirstGo(void* ring, RingWrite write) {
    Ahead& a = g_ahead;
    if (!a.pre_waits) return;
    a.pre_waits = false;
    a.ring = ring;
    a.write = write;
    AheadGo();
}

bool HalfReady() {
    Ahead& a = g_ahead;
    if (a.tail_live) return TailHas(sound::kHalf);   // the pump's half is the first of the ring-out's notes
    if (!a.step2 || !a.live || a.on_caller || !a.thread) return true;
    return bof3::os::EventWait(a.done, 0) == bof3::os::WaitResult::Signalled;
}

void Decode(unsigned char* dst, int size) {
    if (size <= 0) return;
    Settle(true);
    const bool mono = Mono();
    Ahead& a = g_ahead;
    bool finished;
    if (a.tail_live && size == static_cast<int>(sound::kHalf) && a.mono == mono &&
        a.tail_used + sound::kHalf <= sizeof g_ahead_tailbuf - 2 * sound::kHalf && TailHas(sound::kHalf) &&
        a.tail_prog.load() >= a.tail_used + sound::kHalf && a.tail_fin.load() < 0) {
        // Step three: Music_Pump asks between a stop and its ring-out. Its half is the first of the notes the
        // thread renders, as it was the first the stopped synth rendered here; the ring-out takes on from it.
        if (a.check) {
            const bool ended = RenderMix(a.check_mix, mono, g_piece, g_tail_piece, g_check_half, size, nullptr);
            if (ended || std::memcmp(g_check_half, g_ahead_tailbuf + a.tail_used, static_cast<std::size_t>(size)) != 0)
                bof3::Fatal("DIV-0087: BOF3X_MUSIC_THREAD=check: track %03u, the pump's half of a ring-out's notes from "
                            "the second thread is not the one rendered here from the same state (the song's end %d)",
                            a.track, ended ? 1 : 0);
            ++a.checked;
        }
        std::memcpy(dst, g_ahead_tailbuf + a.tail_used, static_cast<std::size_t>(size));
        a.tail_used += sound::kHalf;
        return;
    }
    if (a.live && a.size == size && a.mono == mono) {
        // the half made ahead: the copies it was rendered from are the seam's synths from here on
        const std::uint64_t t0 = bof3::os::Counter();
        if (a.thread && !a.on_caller) bof3::os::EventWait(a.done, bof3::os::kWaitForever);
        const double waited = MsSince(t0);
        if (waited > a.waited_max) a.waited_max = waited;
        g_cost.waited_ms += waited;
        if (a.check) AheadCheck();
        std::memcpy(dst, g_ahead_half, static_cast<std::size_t>(size));
        std::swap(g_s.synth, a.mix.synth);
        if (g_s.tail_on) std::swap(g_s.tail, a.mix.tail);
        g_s.tail_on = a.mix.tail_on;
        g_s.tail_run = a.mix.tail_run;
        g_s.tail_quiet = a.mix.tail_quiet;
        finished = a.finished;
        a.live = false;
        ++a.taken;
        ++a.all_taken;
        a.ms_sum += a.ms;
        if (a.ms > a.ms_max) a.ms_max = a.ms;
    } else {
        if (a.live || a.tail_live) AheadDrop("a Decode of another size or mono setting");
        const std::uint64_t t0 = bof3::os::Counter();
        Mix m = {g_s.synth, g_s.tail, g_s.tail_on, g_s.tail_run, g_s.tail_quiet};
        finished = RenderMix(m, mono, g_piece, g_tail_piece, dst, size, nullptr);
        g_cost.here_ms += MsSince(t0);
        g_cost.here_bytes += static_cast<std::uint32_t>(size);
        g_cost.here_why = !a.on || a.no_thread ? "no second thread" : a.by ? a.by : "none was begun";
        g_s.tail_on = m.tail_on;
        g_s.tail_run = m.tail_run;
        g_s.tail_quiet = m.tail_quiet;
    }
    if (finished) {
        Music_Finished = 1;
        return;
    }
    AheadKick(size, mono);
}

std::uint32_t Fold(std::uint32_t heard) {
    if (!g_s.synth) return heard;
    Settle();
    const int jumps = g_s.synth->LoopJumps();
    const std::uint64_t first = g_s.synth->FirstLoopJumpSample(), last = g_s.synth->LastLoopJumpSample();
    if (jumps < 2 || heard < first || last <= first) return heard;
    const std::uint64_t period = (last - first) / static_cast<std::uint64_t>(jumps - 1);
    if (period == 0) return heard;
    return static_cast<std::uint32_t>(first + (heard - first) % period);
}

// --- The resume, prepared ahead (docs/known-defects.md D447) ------------------
// FastForward steps the SPU's 24 voices for every sample from the song's top
// to the resume point: about 3 ms for each second of the song, in the one
// logic frame that starts the field's song after a battle (133 to 767 ms
// measured). The point is known when the battle starts (music_resume::
// Remember), so a synth of its own is brought to it then, on a second thread,
// from copies of the song and the bank; FastForward takes that synth in place
// of the seam's when the song, the bank, the point and the mono setting are
// the ones it was made from, and waits for it when it is not ready yet. What
// the taken synth then renders is what a new synth renders after the same
// calls (the self-test's oracle).
namespace {
struct Prepared {
    bof3::os::Thread thread = nullptr;
    bof3::os::Event go = nullptr;      // auto-reset: a job waits
    bof3::os::Event done = nullptr;    // manual-reset: the thread holds no job
    std::atomic<bool> cancel{false};
    // The job. The game's thread writes these only while `done` is set.
    bool live = false;                 // `synth` holds a job's result, or will
    psx::MusicSynth* synth = nullptr;
    psx::Song song;
    psx::Bank bank;
    std::vector<std::uint8_t> file;    // the song file's bytes
    std::string bank_path;
    unsigned track = 0;
    std::uint32_t sample = 0;
    bool mono = false;
    bool reached = false;              // FastForward's answer
    bool refused = false;              // the job had no memory (D451): the synth is worth nothing
    double ms = 0.0;                   // what it took
    const char* how = "";              // for the log: where the work was done
};
Prepared g_prepared;

// BOF3X_RESUME (music_seq.h).
enum class ResumeMode { kThread, kForward, kState };
int g_resume_mode = -1;   // the self-test sets it for its two cases
ResumeMode Mode() {
    int& mode = g_resume_mode;
    if (mode < 0) {
        char text[16] = "";
        const std::uint32_t n = bof3::os::GetEnv("BOF3X_RESUME", text, sizeof text);
        if (n == 0 || std::strcmp(text, "state") == 0) mode = static_cast<int>(ResumeMode::kState);
        else if (n < sizeof text && std::strcmp(text, "forward") == 0) mode = static_cast<int>(ResumeMode::kForward);
        else if (n < sizeof text && std::strcmp(text, "thread") == 0) mode = static_cast<int>(ResumeMode::kThread);
        else bof3::Fatal("BOF3X_RESUME must be thread, forward or state");
        if (n != 0) bof3::Log("D447        BOF3X_RESUME=%s", text);
    }
    return static_cast<ResumeMode>(mode);
}

// BOF3X_RESUME=state: the synth as it stood before each half of the ring
// was rendered. `stream` is Begin's count, so a copy of another stream's
// synth is never taken.
struct Kept {
    psx::MusicSynth* synth = nullptr;
    std::uint32_t ring_samples = 0;
    unsigned track = 0;
    std::uint32_t stream = 0;
    bool valid = false;
};
Kept g_kept[4];
unsigned g_kept_next = 0;
std::uint32_t g_kept_count = 0;        // copies made, and what they took: for the log
double g_kept_ms = 0.0, g_kept_ms_max = 0.0;
std::uint32_t g_prepared_taken = 0;    // the self-test reads it
std::uint32_t g_prepared_kept = 0;     // those of them made from a kept state: the self-test reads it

// Begin's calls on the seam's synth and FastForward's, on the job's. In
// pieces of a tenth of a second, so a job no longer wanted ends soon: each
// piece's VSync ticks and voice steps are the whole's, and the reverb unit a
// piece clears is cleared again by the last.
void PreparedRun() {
    Prepared& p = g_prepared;
    const std::uint64_t t0 = bof3::os::Counter();
    p.refused = false;
    try {
        p.synth->LoadBank(p.bank);
        p.synth->SetMono(p.mono);
        p.synth->Play(p.song, 1, 1);
    } catch (const std::bad_alloc&) {
        p.refused = true;
        return;
    }
    p.synth->SetVolume(sound_sp::SongVolume(), sound_sp::SongVolume());  // DIV-0264
    std::uint32_t left = p.sample;
    bool reached = true;
    do {
        const std::uint32_t n = left < 4410 ? left : 4410;
        reached = p.synth->FastForward(n);
        left -= n;
    } while (reached && left != 0 && !p.cancel.load());
    p.reached = reached;
    p.ms = static_cast<double>(bof3::os::Counter() - t0) * 1000.0 / static_cast<double>(bof3::os::CounterFrequency());
}

void PreparedThread(void*) {
    for (;;) {
        bof3::os::EventWait(g_prepared.go, bof3::os::kWaitForever);
        PreparedRun();
        bof3::os::EventSet(g_prepared.done);
    }
}

// The thread holds no job from here on, and its synth is given back.
void PreparedDrop() {
    Prepared& p = g_prepared;
    if (!p.live) return;
    p.cancel.store(true);
    if (p.thread) bof3::os::EventWait(p.done, bof3::os::kWaitForever);
    p.cancel.store(false);
    delete p.synth;
    p.synth = nullptr;
    p.live = false;
}
}  // namespace

namespace {
void SpareFree() {
    PreparedDrop();
    g_prepared.song = psx::Song{};
    g_prepared.bank = psx::Bank{};
    std::vector<std::uint8_t>().swap(g_prepared.file);
    for (Kept& k : g_kept) {
        delete k.synth;
        k = Kept{};
    }
}
}  // namespace

void Snapshot(std::uint32_t ring_samples) {
    if (Mode() != ResumeMode::kState || !g_s.active || !g_s.synth) return;
    Settle();
    const std::uint64_t t0 = bof3::os::Counter();
    struct Add { std::uint64_t t0; ~Add() { g_cost.snapshot_ms += MsSince(t0); } } add{t0};
    Kept& k = g_kept[g_kept_next++ % 4];
    k.valid = false;
    try {
        bof3::memory_refused::Test("kept");
        if (!k.synth) k.synth = new psx::MusicSynth;
        *k.synth = *g_s.synth;
    } catch (const std::bad_alloc&) {
        bof3::memory_refused::Say("a kept state of the song; a resume starts from an older one or replays the song");
        return;
    }
    k.ring_samples = ring_samples;
    k.track = g_s.track;
    k.stream = g_stream;
    k.valid = true;
    const double ms = static_cast<double>(bof3::os::Counter() - t0) * 1000.0 / static_cast<double>(bof3::os::CounterFrequency());
    ++g_kept_count;
    g_kept_ms += ms;
    if (ms > g_kept_ms_max) g_kept_ms_max = ms;
}

std::uint32_t RenderTail(unsigned char* dst, unsigned size) {
    Settle(true);
    struct Add { std::uint64_t t0; ~Add() { g_cost.tail_ms += MsSince(t0); } } add{bof3::os::Counter()};
    Ahead& a = g_ahead;
    const bool mono = Mono();
    if (a.tail_live && a.mono == mono && a.tail_used + size <= sizeof g_ahead_tailbuf) {
        // Step three: the notes were rendered since the stop, from copies. The thread is stopped once it has
        // the bytes asked for (TailReady said so; else it is waited for here).
        const std::uint64_t t0 = bof3::os::Counter();
        if (a.thread && !a.on_caller && a.tail_prog.load() < a.tail_used + size)
            bof3::os::EventWait(a.done, bof3::os::kWaitForever);
        TailStop();
        g_cost.waited_ms += MsSince(t0);
        const unsigned used = a.tail_used;
        a.tail_live = false;
        a.tail_used = 0;
        a.by = "the ring-out";
        if (a.tail_ms > a.tail_ms_max) a.tail_ms_max = a.tail_ms;
        if (a.tail_fin.load() < 0 && (a.tail_ended || a.tail_T >= used + size) && a.tail_T >= used) {
            const unsigned left = a.tail_T - used;
            const unsigned n = left < size ? left : size;
            const unsigned char* const notes = g_ahead_tailbuf + used;
            if (a.check) {
                // BOF3X_MUSIC_THREAD=check: the loop again, here, from the second copies, for this size
                std::atomic<int> fin{-1};
                const unsigned here = TailLoop(a.check_mix, mono, g_piece, g_tail_piece, g_check_half, size, nullptr, &fin);
                unsigned at = 0;
                while (at < n && at < here && g_check_half[at] == notes[at]) ++at;
                if (here != n || at != n || fin.load() >= 0)
                    bof3::Fatal("DIV-0087: BOF3X_MUSIC_THREAD=check: track %03u, a ring-out's notes from the second thread "
                                "are not the ones rendered here from the same state: %u bytes of %u asked against %u, "
                                "first other byte %u, the song's end %d",
                                a.track, n, size, here, at, fin.load());
                ++a.checked;
            }
            std::memcpy(dst, notes, n);
            std::memset(dst + n, 0, size - n);
            if (a.tail_ended && left <= size) {
                // the notes ended inside what was asked: the copies stand where the loop here would have left the synths
                std::swap(g_s.synth, a.mix.synth);
                if (g_s.tail_on) std::swap(g_s.tail, a.mix.tail);
                g_s.tail_on = a.mix.tail_on;
                g_s.tail_run = a.mix.tail_run;
                g_s.tail_quiet = a.mix.tail_quiet;
                ++a.tails_whole;
                ++a.all_tails_whole;
                if (a.step2) AheadKick(static_cast<int>(sound::kHalf), mono);
            } else {
                // they go on past it: the seam's synths are `size` bytes behind until Settle, the job renders them again, unheard
                ++a.tails_part;
                ++a.all_tails_part;
                if (!AheadKick(static_cast<int>(sound::kHalf), mono, static_cast<int>(used + size), true)) {
                    // No job (D451): rendered again here, unheard. The thread holds none, so its buffer is free.
                    Mix m = {g_s.synth, g_s.tail, g_s.tail_on, g_s.tail_run, g_s.tail_quiet};
                    RenderMix(m, mono, g_piece, g_tail_piece, g_ahead_pre, static_cast<int>(used + size), nullptr);
                    g_s.tail_on = m.tail_on;
                    g_s.tail_run = m.tail_run;
                    g_s.tail_quiet = m.tail_quiet;
                }
            }
            return n / 4;
        }
        // the song ended in them, or they ended before the pump's half did: in place, below, after that half
        a.tail_live = true;
        a.tail_used = used;
        AheadDrop("the ring-out");
    } else {
        AheadDrop("the ring-out");
    }
    unsigned done = 0;
    while (done < size) {
        const unsigned n = size - done < kPiece * 4u ? size - done : kPiece * 4u;
        Decode(dst + done, static_cast<int>(n));
        bool zero = true;
        for (unsigned i = 0; i < n && zero; ++i) zero = dst[done + i] == 0;
        done += n;
        if (zero && !g_s.synth->Sounding() && !g_s.tail_on) break;
    }
    std::memset(dst + done, 0, size - done);
    // Music_Pump's next half from where this leaves the synth: begun now, so that pump finds it made
    if (g_ahead.step2) AheadKick(static_cast<int>(sound::kHalf), Mono());
    return done / 4;
}

namespace {
void PrepareMade(unsigned track, std::uint32_t sample, std::uint32_t heard, bool now);
}  // namespace

// A refusal (D451) leaves nothing made ahead: the resume is then FastForward's
// replay on the game's thread, as it was before D447.
void Prepare(unsigned track, std::uint32_t sample, std::uint32_t heard, bool now) {
    if (!g_s.active || !g_s.synth || !g_s.song_file || g_s.track != track) return;
    bof3::memory_refused::Test("uncaught");
    try {
        PrepareMade(track, sample, heard, now);
    } catch (const std::bad_alloc&) {
        // thrown before `live` is set and before the thread is given the job
        delete g_prepared.synth;
        g_prepared.synth = nullptr;
        bof3::memory_refused::Say("the synth of a song's resume; the resume replays the song instead");
    }
}

namespace {
void PrepareMade(unsigned track, std::uint32_t sample, std::uint32_t heard, bool now) {
    Settle();
    Prepared& p = g_prepared;
    PreparedDrop();
    if (!now && Mode() == ResumeMode::kForward) return;
    bof3::memory_refused::Test("resume");
    if (!now && Mode() == ResumeMode::kState) {
        const Kept* from = nullptr;
        for (const Kept& k : g_kept)
            if (k.valid && k.stream == g_stream && k.track == track && k.ring_samples <= heard &&
                (!from || k.ring_samples > from->ring_samples))
                from = &k;
        if (from) {
            const std::uint64_t t0 = bof3::os::Counter();
            p.synth = new psx::MusicSynth(*from->synth);
            // Rendered, not skipped: the reverb's memory goes on from the copy's.
            static std::int16_t unheard[2 * kPiece];   // static: a task's slice is 16 KB (known-defects D444)
            std::uint32_t left = heard - from->ring_samples;
            while (left != 0) {
                const std::uint32_t n = left < static_cast<std::uint32_t>(kPiece) ? left : static_cast<std::uint32_t>(kPiece);
                p.synth->Render(unheard, static_cast<int>(n));
                left -= n;
            }
            if (p.synth->Ended()) {
                // A once-only song asked past its end: nothing made ahead, FastForward runs it out and
                // Music_Start starts it from the top, as before D447 (the copy rendered is not that synth).
                delete p.synth;
                p.synth = nullptr;
                return;
            }
            const std::uint8_t* const bytes = static_cast<const std::uint8_t*>(g_s.song_file);
            p.file.assign(bytes, bytes + g_s.song_size);
            p.bank_path = g_s.bank_path;
            p.track = track;
            p.sample = sample;
            p.mono = Mono();
            p.reached = true;
            p.refused = false;
            p.ms = static_cast<double>(bof3::os::Counter() - t0) * 1000.0 / static_cast<double>(bof3::os::CounterFrequency());
            p.how = "from a kept state, in the frame of the halt";
            p.live = true;
            ++g_prepared_kept;
            bof3::Log("D447        track %03u's state kept %u samples before the point heard (%u): %.1f ms to copy it and render to the "
                      "point; %u states kept so far, %.2f ms each, %.2f ms at most",
                      track, static_cast<unsigned>(heard - from->ring_samples), static_cast<unsigned>(heard), p.ms,
                      static_cast<unsigned>(g_kept_count), g_kept_count ? g_kept_ms / g_kept_count : 0.0, g_kept_ms_max);
            return;
        }
        bof3::Log("D447        track %03u: no state kept at or before sample %u: the second thread's replay instead", track,
                  static_cast<unsigned>(heard));
    }
    if (!now && !p.thread) {
        p.go = bof3::os::EventCreate(false, false);
        p.done = bof3::os::EventCreate(true, true);
        if (p.go && p.done) p.thread = bof3::os::StartThread(PreparedThread, nullptr);
        if (!p.thread) return;   // no thread: the resume is FastForward's on the game's, as it was
    }
    p.synth = new psx::MusicSynth;
    p.song = *g_s.song;
    p.bank = *g_s.bank;
    const std::uint8_t* const bytes = static_cast<const std::uint8_t*>(g_s.song_file);
    p.file.assign(bytes, bytes + g_s.song_size);
    p.bank_path = g_s.bank_path;
    p.track = track;
    p.sample = sample;
    p.mono = Mono();
    p.how = "on the second thread";
    p.live = true;
    if (now) {
        PreparedRun();
        return;
    }
    bof3::os::EventReset(p.done);
    bof3::os::EventSet(p.go);
}
}  // namespace

bool FastForward(std::uint32_t frames) {
    AheadDrop("the resume");
    struct Add { std::uint64_t t0; ~Add() { g_cost.resume_ms += MsSince(t0); } } add{bof3::os::Counter()};
    Prepared& p = g_prepared;
    if (p.live && p.track == g_s.track && p.sample == frames && p.bank_path == g_s.bank_path && p.mono == Mono() &&
        g_s.song_file && p.file.size() == g_s.song_size && std::memcmp(p.file.data(), g_s.song_file, g_s.song_size) == 0) {
        const std::uint64_t t0 = bof3::os::Counter();
        if (p.thread) bof3::os::EventWait(p.done, bof3::os::kWaitForever);
        const double waited = static_cast<double>(bof3::os::Counter() - t0) * 1000.0 / static_cast<double>(bof3::os::CounterFrequency());
        if (p.refused) {
            PreparedDrop();
            bof3::memory_refused::Say("the bank of a song's resume; the resume replays the song instead");
            return FastForward(frames);   // nothing is live now: the replay below
        }
        // The seam's synth holds only Begin's Play of this song, nothing heard
        // (the last song's notes ran out in it, or are the tail's).
        delete g_s.synth;
        g_s.synth = p.synth;
        g_s.synth_bank = p.bank_path;
        p.synth = nullptr;
        p.live = false;
        ++g_prepared_taken;
        bof3::Log("D447        track %03u's resume at sample %u was made ahead: %.1f ms %s, %.1f ms waited for here",
                  g_s.track, static_cast<unsigned>(frames), p.ms, p.how, waited);
        return p.reached;
    }
    g_s.synth->SetMono(Mono());
    const std::uint64_t t0 = bof3::os::Counter();
    const bool reached = g_s.synth->FastForward(frames);
    const double ms = static_cast<double>(bof3::os::Counter() - t0) * 1000.0 / static_cast<double>(bof3::os::CounterFrequency());
    // A resume with no synth made ahead, where the frame can feel it: the line names the path still to be given one.
    if (ms >= 5.0)
        bof3::Log("D447        track %03u's resume at sample %u was replayed in this frame: %.1f ms on the game's thread",
                  g_s.track, static_cast<unsigned>(frames), ms);
    return reached;
}

std::int32_t Level(float volume) {
    int v;
    if (!(volume >= 1.0f)) v = 1;  // NaN too: the original's _ftol gives 0 for it, which libsnd makes 1
    else if (volume >= 127.0f) v = 127;
    else v = static_cast<int>(volume);
    return std::lround(4000.0 * std::log10(v / 127.0));
}

void Quiesce() {
    TailAbandon();
    Settle();
}

void Release() {
    TailAbandon();
    AheadDrop("a release");
    AheadLog();
    NoteStop();
    if (g_s.synth) g_s.synth->Stop();
    g_s.active = false;
}

void Stop() {
    // A second stop of a song already stopped - Music_Stop at the end of the fade its ring-out went under - changes
    // nothing in the synth, so it does not wait for what the thread still does for that ring-out (D449): the job
    // stays, for a Decode to settle or the release to drop.
    if (g_s.synth && g_s.active && !g_s.synth->Playing() &&
        (g_ahead.tail_live || (g_ahead.pre_owed && !g_ahead.pre_waits && !g_ahead.write)))
        return;
    Settle();
    if (g_s.synth && g_s.active) {
        AheadDrop("a stop");
        NoteStop();
        g_s.synth->Stop();
    }
}

bool PcFirst() { return g_s.armed && g_s.source == 'c'; }

bool StreamPath(const char* name, char* out, std::size_t cap) {
    if (!g_s.source || g_s.stream_dirs.empty()) return false;
    for (const std::string& d : g_s.stream_dirs) {
        if (d.empty()) {
            std::snprintf(out, cap, "SND\\%s.DAT", name);
            if (g_s.exists(out)) {
                bof3::Log("sound       DIV-0150: stream %s from %s", name, out);
                out[0] = 0;  // the install's: the caller formats the original's own name
                return true;
            }
        } else {
            std::snprintf(out, cap, "%s\\%s.DAT", d.c_str(), name);
            if (g_s.exists(out)) {
                bof3::Log("sound       DIV-0150: stream %s from %s", name, out);
                return true;
            }
        }
    }
    // in none: the first choice's, whose failed open the caller reports (DIV-0129)
    const std::string& d = g_s.stream_dirs.front();
    if (d.empty()) out[0] = 0;
    else std::snprintf(out, cap, "%s\\%s.DAT", d.c_str(), name);
    return true;
}

namespace {

// DIV-0150: the directories a chosen source puts in order, for the songs
// (part "bgm") or the streams ("snd"): its disc's, then the other disc's; the
// PC's MP3s are the install's, outside these lists. The PlayStation's are
// base\ on a PlayStation base; the PSP's are base\ on a PSP base (a PSP-only
// cache, DIV-0103), else the PSP layer of that part (DIV-0109's psp-music,
// DIV-0110's psp-snd; recipes/suites.toml) when the cache offers it. The
// PlayStation's streams beside a PC install are base\psx-jingles (the importer
// keeps them out of base\snd there), so its stream directories are that, then
// base\snd.
std::vector<std::string> SourceDirs(const char* root, bool psp_base, bool psp_first, const char* part) {
    const bool bgm = std::strcmp(part, "bgm") == 0;
    const auto is_dir = [](const std::string& d) {
        return bof3::os::IsDirectory(d.c_str());
    };
    std::vector<std::string> psx, psp;
    const std::string base = std::string(root) + "\\base\\" + part;
    const char* const layer = bgm ? "psp-music" : "psp-snd";
    if (psp_base) {
        if (is_dir(base)) psp.push_back(base);
    } else {
        const std::string jingles = std::string(root) + "\\base\\psx-jingles";
        if (!bgm && is_dir(jingles)) psx.push_back(jingles);
        if (is_dir(base)) psx.push_back(base);
        if (dat_cache::HasLayerPart(layer, part)) psp.push_back(std::string(root) + "\\opt\\" + layer + "\\" + part);
    }
    std::vector<std::string> out = psp_first ? psp : psx;
    const std::vector<std::string>& second = psp_first ? psx : psp;
    out.insert(out.end(), second.begin(), second.end());
    return out;
}

const char* SourceName(char source) {
    return source == 'x' ? "the PlayStation's" : source == 'p' ? "the PSP's" : "the PC's MP3s";
}

}  // namespace

void Arm() {
    {
        // DIV-0250: after every self-test, which ran the seam without it but
        // for its own case
        const std::uint8_t was = 0, is = 1;
        bof3::PatchBytes("SongStartsQuiet", &g_song_starts_quiet, &was, &is, 1);
        bof3::Log("DIV-0250    a sequenced song starts after the last one's notes and echo have run out, unheard "
                  "(on unless the line above says OFF)");
    }
    {
        // The ring's next half on a second thread: after every self-test, as DIV-0250's switch
        char text[8] = "";
        const std::uint32_t t = bof3::os::GetEnv("BOF3X_MUSIC_THREAD", text, sizeof text);
        if (t >= sizeof text || (t != 0 && std::strcmp(text, "0") != 0 && std::strcmp(text, "1") != 0 &&
                                 std::strcmp(text, "half") != 0 && std::strcmp(text, "two") != 0 &&
                                 std::strcmp(text, "check") != 0))
            bof3::Fatal("BOF3X_MUSIC_THREAD must be 0, 1, half, two or check");
        g_ahead.on = t == 0 || text[0] != '0';
        g_ahead.step2 = g_ahead.on && text[0] != 'h';
        g_ahead.step3 = g_ahead.step2 && text[0] != 't';
        g_ahead.check = text[0] == 'c';
        if (t != 0)
            bof3::Log("DIV-0087    BOF3X_MUSIC_THREAD=%s: each half of the ring is rendered %s", text,
                      g_ahead.check   ? "ahead, on a second thread, and again on the game's to compare the two"
                      : g_ahead.step3 ? "ahead, on a second thread"
                      : g_ahead.step2 ? "ahead, on a second thread; a cut song's notes in the tick, on the game's "
                                        "thread (steps one and two alone)"
                      : g_ahead.on    ? "ahead, on a second thread; a stream's first half whole in its first frame, and "
                                        "the pump waits for a half not ready (step one alone)"
                                      : "in the pump, on the game's thread");
    }
    char mode[8];
    const std::uint32_t m = bof3::os::GetEnv("BOF3X_MUSIC", mode, sizeof mode);
    // DIV-0150: psx, psp, pc choose a source; seq and mp3 (DIV-0087) as before
    if (m >= sizeof mode || (m != 0 && std::strcmp(mode, "seq") != 0 && std::strcmp(mode, "mp3") != 0 &&
                             std::strcmp(mode, "psx") != 0 && std::strcmp(mode, "psp") != 0 &&
                             std::strcmp(mode, "pc") != 0))
        bof3::Fatal("DIV-0150: BOF3X_MUSIC must be psx, psp, pc, seq or mp3");
    const char source = m == 0 ? 0 : std::strcmp(mode, "psx") == 0 ? 'x' : std::strcmp(mode, "psp") == 0 ? 'p'
                                                                   : std::strcmp(mode, "pc") == 0    ? 'c'
                                                                                                      : 0;
    char root[bof3::os::kMaxPath];
    const std::uint32_t n = bof3::os::GetEnv("BOF3X_CACHE", root, sizeof root);
    if (n >= sizeof root) bof3::Fatal("DIV-0087: BOF3X_CACHE is %u characters", static_cast<std::uint32_t>(n));
    if (n == 0) {
        bof3::Log("DIV-0087    no cache (BOF3X_CACHE unset): every track plays its MP3");
        return;
    }
    std::size_t len = n;
    while (len > 1 && (root[len - 1] == '\\' || root[len - 1] == '/')) root[--len] = 0;
    if (!bof3::os::IsDirectory(root))
        bof3::Fatal("DIV-0087: BOF3X_CACHE=%s is not a directory", root);
    if (len > kRootMax)
        bof3::Fatal("DIV-0087: BOF3X_CACHE=%s is %u characters; its longest path (a bank) must stay within MAX_PATH, "
                    "so at most %u",
                    root, static_cast<unsigned>(len), static_cast<unsigned>(kRootMax));
    char bgm[bof3::os::kMaxPath + 16];
    std::snprintf(bgm, sizeof bgm, "%s\\base\\bgm", root);
    const bool base = bof3::os::IsDirectory(bgm);
    // DIV-0109: the layers BOF3X_OPT names with a bgm part (DatLoad_Inject read
    // and checked them; dat_cache answers for the same root, BOF3X_CACHE)
    std::vector<std::string> layers;
    for (const std::string& l : dat_cache::LayersWith("bgm")) {
        // its longest path: <root>\opt\<layer>\bgm\bank\ + a 15-character bank + .DAT
        if (len + sizeof "\\opt\\" - 1 + l.size() + sizeof "\\bgm\\bank\\" - 1 + 15 + sizeof ".DAT" - 1 > kPathMax)
            bof3::Fatal("DIV-0109: BOF3X_CACHE=%s with layer %s: its banks' paths would pass MAX_PATH; a shorter cache "
                        "path, or leave %s out of BOF3X_OPT", root, l.c_str(), l.c_str());
        layers.push_back(std::string(root) + "\\opt\\" + l + "\\bgm");
    }
    if (source) {
        // DIV-0150: the chosen source's order, BOF3X_OPT's bgm layers aside
        const std::wstring wroot(root, root + len);
        const bool psp_base = bof3x::ManifestPspBase(bof3x::ManifestRead(wroot));
        const std::vector<std::string> dirs = SourceDirs(root, psp_base, source == 'p', "bgm");
        for (const std::string& d : dirs)
            if (d.size() + sizeof "\\bank\\" - 1 + 15 + sizeof ".DAT" - 1 > kPathMax)
                bof3::Fatal("DIV-0150: BOF3X_CACHE=%s: the banks' paths under %s would pass MAX_PATH; a shorter cache "
                            "path", root, d.c_str());
        std::memcpy(g_s.root, root, len + 1);
        g_s.source = source;
        g_s.dirs = dirs;
        // the streams: under the cache's data only (dat_cache configured), as SoundPath
        g_s.stream_dirs.clear();
        if (dat_cache::Root()) g_s.stream_dirs = SourceDirs(root, psp_base, source == 'p', "snd");
        g_s.stream_dirs.insert(source == 'c' ? g_s.stream_dirs.begin() : g_s.stream_dirs.end(), std::string());
        if (!dirs.empty()) {
            Objects();
            for (const std::string& d : dirs) CheckCache(d.c_str());
            g_s.armed = 1;
        }
        std::string order = source == 'c' ? "BGM\\" : "";
        for (const std::string& d : dirs) order += (order.empty() ? "" : ", ") + d.substr(len + 1);
        if (source != 'c') order += (order.empty() ? "" : ", ") + std::string("BGM\\");
        bof3::Log("DIV-0150    music from %s first (BOF3X_MUSIC=%s): songs from %s, the first that has the track",
                  SourceName(source), mode, order.c_str());
        std::string streams;
        for (const std::string& d : g_s.stream_dirs)
            streams += (streams.empty() ? "" : ", ") + (d.empty() ? std::string("SND\\") : d.substr(len + 1));
        bof3::Log("DIV-0150    the 11 recorded streams from %s, the first that has the file", streams.c_str());
        return;
    }
    if (!base && layers.empty()) {
        bof3::Log("DIV-0087    BOF3X_CACHE=%s has no base\\bgm: every track plays its MP3", root);
        return;
    }
    if (m != 0 && std::strcmp(mode, "mp3") == 0) {
        bof3::Log("DIV-0087    BOF3X_MUSIC=mp3: every track plays its MP3 (the cache %s not used for music%s)", root,
                  layers.empty() ? "" : "; the named layers' songs neither: music= chooses the MP3s over every song");
        return;
    }
    std::memcpy(g_s.root, root, len + 1);
    g_s.dirs.assign(layers.rbegin(), layers.rend());
    if (base) g_s.dirs.push_back(bgm);
    Objects();
    for (const std::string& d : layers) CheckCache(d.c_str());
    if (base) CheckCache(bgm);
    g_s.armed = 1;
    for (const std::string& d : layers)
        bof3::Log("DIV-0109    songs from %s first, where it has the song (the layer named in BOF3X_OPT)", d.c_str());
    bof3::Log("DIV-0087    music from the cache where it has the song: %s\\base\\bgm (BOF3X_MUSIC=mp3 for the MP3s)",
              root);
}

// --- BOF3X_SHADOW=sound -------------------------------------------------------
namespace {

constexpr char kTestRoot[] = "T:\\bof3x-selftest";
constexpr unsigned kHalf = sound::kHalf;

void Put16(std::vector<std::uint8_t>& b, unsigned v) {
    b.push_back(static_cast<std::uint8_t>(v));
    b.push_back(static_cast<std::uint8_t>(v >> 8));
}
void Put32(std::vector<std::uint8_t>& b, std::uint32_t v) {
    Put16(b, v & 0xFFFF);
    Put16(b, v >> 16);
}
void PutName(std::vector<std::uint8_t>& b, const char* s) {
    for (std::size_t i = 0; i < 16; ++i) b.push_back(i < std::strlen(s) ? static_cast<std::uint8_t>(s[i]) : 0);
}

// docs/seq-format.md section 2, version 2: `programs` programs (0, 1, ...)
// of one tone each over the keyboard, centre 60, reverb on (off when
// `reverb` is false), and one looping
// sample - a zero block, then two blocks of a triangle at shift 0, filter 0
// (the host tests' bank, tools/bgm/host/seq_tests.cpp MakeBank).
std::vector<std::uint8_t> TestBank(const char* name = "SELFTEST", int programs = 1, bool reverb = true) {
    std::vector<std::uint8_t> b;
    b.insert(b.end(), {'B', 'F', '3', 'B'});
    Put32(b, 2);
    PutName(b, name);
    Put16(b, static_cast<unsigned>(programs)); Put16(b, static_cast<unsigned>(programs)); Put16(b, 1);  // ps, ts, vs
    b.insert(b.end(), {127, 64, 0, 0, 0, 0});      // mvol, pan, attr1, attr2, 0
    for (int p = 0; p < 128; ++p) {
        if (p < programs) b.insert(b.end(), {1, 127, 0, 0, 64, static_cast<std::uint8_t>(p), 0, 0});
        else b.insert(b.end(), {0, 0, 0, 0, 0, 0xFF, 0, 0});
    }
    for (int t = 0; t < 16 * programs; ++t) {
        if (t % 16 == 0) {
            b.insert(b.end(), {0, static_cast<std::uint8_t>(reverb ? 4 : 0), 127, 64, 60, 0, 0, 127, 0, 0, 0, 0, 0, 0, 0, 0});
            Put16(b, 0x00FF); Put16(b, 0x1FC0); Put16(b, static_cast<unsigned>(t / 16)); Put16(b, 1);
        } else {
            b.insert(b.end(), 24, 0);
        }
    }
    Put32(b, 0); Put32(b, 48);
    std::vector<std::uint8_t> body(48, 0);
    for (int k = 0; k < 2; ++k) {
        std::uint8_t* blk = &body[16 + 16 * static_cast<std::size_t>(k)];
        blk[1] = k == 0 ? 0x04 : 0x03;  // loop start; loop end + repeat
        for (int i = 0; i < 28; ++i) {
            const int x = k * 28 + i;
            const int v = (x < 28 ? x / 2 : (55 - x) / 2) - 7;
            const std::uint8_t nib = static_cast<std::uint8_t>(v & 0xF);
            blk[2 + i / 2] |= static_cast<std::uint8_t>(i & 1 ? nib << 4 : nib);
        }
    }
    b.insert(b.end(), body.begin(), body.end());
    return b;
}

// docs/seq-format.md section 1: resolution 48 at 120 bpm (16 tenths of a tick
// a VSync), four notes over 96 ticks; `loops` with the loop markers (the whole
// song the body), else without them, once; on program `program` of `bank`.
std::vector<std::uint8_t> TestSong(unsigned number, bool loops, const char* bank = "SELFTEST", std::uint8_t program = 0) {
    struct E { std::uint32_t tick; std::uint8_t st, d1, d2; };
    std::vector<E> ev = {{0, 0xC0, program, 0}, {0, 0xB0, 7, 100}};
    if (loops) ev.insert(ev.end(), {{0, 0xB0, 99, 20}, {0, 0xB0, 6, 127}});
    ev.insert(ev.end(), {{0, 0x90, 60, 100}, {24, 0x90, 60, 0}, {48, 0x90, 64, 100}, {60, 0x90, 72, 90},
                         {72, 0x90, 64, 0}, {84, 0x90, 72, 0}});
    if (loops) ev.push_back({96, 0xB0, 99, 30});
    ev.push_back({96, 0xFF, 0x2F, 0});
    std::vector<std::uint8_t> b;
    b.insert(b.end(), {'B', 'F', '3', 'S'});
    Put32(b, 1);
    Put32(b, loops ? 1 : 0);
    PutName(b, bank);
    Put16(b, number); Put16(b, 0); Put16(b, 48); Put16(b, 0);
    Put32(b, 500000);
    Put32(b, static_cast<std::uint32_t>(ev.size()));
    Put32(b, loops ? 0 : 0xFFFFFFFFu);
    Put32(b, loops ? 96 : 0xFFFFFFFFu);
    Put32(b, 96);
    for (const E& e : ev) {
        Put32(b, e.tick);
        b.insert(b.end(), {e.st, e.d1, e.d2, 0});
        Put32(b, 0);
    }
    return b;
}

// The file layer, the heap, the decoder and the buffer, stood in for.
struct TestFile { std::string path; const std::vector<std::uint8_t>* bytes; unsigned opens; };
std::vector<TestFile>* g_files;
const std::vector<std::uint8_t>* g_handles[4];
std::vector<std::string>* g_names;   // every path file_open was asked for
int g_decoders_opened;
std::vector<std::uint8_t>* g_capture; // what Music_CreateBuffer's stand-in decoded
std::vector<std::int32_t>* g_levels;          // what SetVolume was given

TestFile* Lookup(const char* path) {
    for (TestFile& f : *g_files)
        if (f.path == path) return &f;
    return nullptr;
}
bool TestExists(const char* path) { return Lookup(path) != nullptr; }
int TestSprintf(char* out, const char* format, ...) {
    va_list args;
    va_start(args, format);
    const int n = std::vsprintf(out, format, args);
    va_end(args);
    return n;
}
void* __cdecl TestMalloc(unsigned n) { return std::malloc(n ? n : 1); }
void __cdecl TestFree(void* p) { std::free(p); }
int __cdecl TestOpen(const char* path, int, int) {
    g_names->push_back(path);
    TestFile* f = Lookup(path);
    if (!f) return -1;
    for (int h = 0; h < 4; ++h)
        if (!g_handles[h]) {
            g_handles[h] = f->bytes;
            ++f->opens;
            return h;
        }
    bof3::Fatal("DIV-0087 self-test: more than four files open");
}
int __cdecl TestSize(int h) { return static_cast<int>(g_handles[h]->size()); }
unsigned __cdecl TestRead(int h, void* dst, unsigned n) {
    const unsigned have = static_cast<unsigned>(g_handles[h]->size());
    if (n > have) n = have;
    std::memcpy(dst, g_handles[h]->data(), n);
    return n;
}
void __cdecl TestClose(int h) { g_handles[h] = nullptr; }
void* __cdecl TestOpenDecoder(const void*, unsigned) {
    ++g_decoders_opened;
    return nullptr;
}
// Music_CreateBuffer's work as far as the stream goes: its first half decoded
// (through g.music_decode, ours); no DirectSound buffer.
std::uint32_t g_test_rests = 0;   // first halves whose rest came through FirstGo's write
std::uint32_t g_test_tails[2];    // ring-outs taken from a job: whole, in part
void* __cdecl TestCreateBuffer() {
    const std::size_t at = g_capture->size();
    g_capture->resize(at + kHalf);
    if (FirstShort()) {
        // as Music_CreateBuffer under step two: the first piece, then the rest where the ring has it
        DecodeFirst(g_capture->data() + at, static_cast<int>(kHalf));
        FirstGo(nullptr, [](void*, const unsigned char* bytes, unsigned offset, unsigned size) {
            std::memcpy(g_capture->data() + g_capture->size() - kHalf + offset, bytes, size);
            ++g_test_rests;
        });
        return nullptr;
    }
    g.music_decode(g_capture->data() + at, static_cast<int>(kHalf));
    return nullptr;
}
std::int32_t __stdcall TestSetVolume(void*, std::uint32_t level) {
    g_levels->push_back(static_cast<std::int32_t>(level));
    return 0;
}
std::int32_t __stdcall TestUnexpected(void*) { bof3::Fatal("DIV-0087 self-test: a DirectSound method other than SetVolume"); }
const void* g_vtable[0x54 / 4];
struct FakeBuffer { const void* const* vtable; } g_buffer = {g_vtable};

// `m` started as Begin starts it, rendered in Decode's pieces; `ended` (when
// given) the first piece boundary after which Ended() held, or -1, and zeros
// after it. The synth
// is the caller's and lives across songs, as the game's does: a song that
// follows another starts over the first's release tails and reverb, as on the
// PlayStation's SPU, and its end waits for every voice's envelope.
std::vector<std::int16_t> Reference(psx::MusicSynth* m, const std::vector<std::uint8_t>& song_bytes, int frames,
                                    int* ended = nullptr) {
    psx::Song song;
    psx::LoadSong(song_bytes.data(), song_bytes.size(), &song);
    m->SetMono(Mono());
    m->Play(song, 1, 1);
    m->SetVolume(127, 127);
    std::vector<std::int16_t> out(2 * static_cast<std::size_t>(frames));
    if (ended) {
        *ended = -1;
        // rendering stops at the end, as Decode's does, so the synth is left
        // where the game's is for the song that follows
        for (int done = 0; done < frames && *ended < 0; done += kPiece) {
            const int n = frames - done < kPiece ? frames - done : kPiece;
            m->Render(out.data() + 2 * static_cast<std::size_t>(done), n);
            if (m->Ended()) *ended = done + n;
        }
    } else {
        m->Render(out.data(), frames);
    }
    return out;
}

bool Opened(const char* name) {
    for (const std::string& n : *g_names)
        if (n == name) return true;
    return false;
}

// The ring's halves made ahead (docs/music-thread-round.md section 4): one
// run of the seam on new synths - a looping song, the same started over
// itself (DIV-0250's tail mixed in), a half thrown away and rendered again, a
// Decode of another size, a half at the other mono setting, a stop and its
// ring-out, and a once-only song to its end - with `ahead` 0 every half in
// place, 3 as 2 with step three (each ring-out's notes made ahead), 2 as 1 with step two (a stream's first half in two parts, a half
// begun after the ring-out), 1 each made ahead on this thread (no thread starts inside a
// self-test: they run under the loader's lock). Everything the seam gave, and
// Music_Finished and the tail's flag after each call, into `out`.
// The caller's stand-ins are in place.
bool AheadRunCase(int ahead, std::vector<std::uint8_t>* capture, std::vector<std::uint8_t>* out, std::uint32_t* taken,
                  std::uint32_t* thrown, int* failed_at) {
    Ahead& a = g_ahead;
    psx::MusicSynth* const game_synth = g_s.synth;
    psx::MusicSynth* const game_tail = g_s.tail;
    const std::string game_synth_bank = g_s.synth_bank, game_tail_bank = g_s.tail_bank;
    g_s.synth = new psx::MusicSynth;
    g_s.tail = nullptr;
    g_s.synth_bank.clear();
    g_s.tail_bank.clear();
    g_s.tail_on = false;
    g_s.stop_seen = false;
    a.on = a.on_caller = ahead != 0;
    a.step2 = ahead >= 2;
    a.step3 = ahead == 3;
    const std::uint32_t taken_before = a.all_taken, thrown_before = a.all_thrown;
    const std::uint32_t whole_before = a.all_tails_whole, part_before = a.all_tails_part;
    volatile unsigned char* const mono_at = Wide(volatile unsigned char*, ::bof3::Img(Config_SoundMono_addr));
    const unsigned char mono_was = *mono_at;
    capture->clear();
    out->clear();
    bool ok = true;
    const auto check = [&](bool holds, int step) {
        if (!holds && ok) *failed_at = step;
        ok = ok && holds;
    };
    const auto flush = [&] {
        out->insert(out->end(), capture->begin(), capture->end());
        out->push_back(static_cast<std::uint8_t>(Music_Finished));
        out->push_back(static_cast<std::uint8_t>(g_s.tail_on));
        capture->clear();
    };
    const auto start = [&](unsigned track) {
        check(Music_LoadFile(track) == 0, 1);
        Music_Start(Music_File, static_cast<unsigned>(Music_FileSize), Music_FileLoops);
        flush();
    };
    const auto halves = [&](int n, unsigned size = sound::kHalf) {
        for (int i = 0; i < n && !Music_Finished; ++i) {
            capture->resize(size);
            Music_Decode(capture->data(), static_cast<int>(size));
            flush();
        }
    };
    g_song_starts_quiet = 1;
    start(11);
    halves(3);                 // to tick 64 of the song's second pass: two notes sound
    start(11);                 // over itself: the tail kept, and copied with the synth
    check(g_s.tail_on, 2);
    halves(3);
    AheadDrop("the self-test");   // a half made ahead and thrown away: the next is rendered again, in place
    halves(1);
    halves(1, 4096);           // another size: in place
    halves(1);
    *mono_at = static_cast<unsigned char>(!mono_was);   // made for the other setting: in place
    halves(1);
    *mono_at = mono_was;
    halves(2);
    // a ring-out of 10,000 bytes, no whole number of pieces and inside the notes: the pump's halves go on in them
    Stop();
    TailAhead();
    capture->resize(10000);
    check(RenderTail(capture->data(), 10000) == 2500, 5);
    flush();
    halves(2);
    // and one of nearly two halves, of what is left of them (this song's notes do not end inside it: the case
    // of notes that end inside what is asked is BOF3X_MUSIC_THREAD=check's, in play)
    TailAhead();
    halves(1);   // Music_Pump between the stop and its ring-out: the first half of the same notes
    capture->resize(2 * sound::kHalf - 8);
    const std::uint32_t tail_samples = RenderTail(capture->data(), 2 * sound::kHalf - 8);
    flush();
    check(tail_samples != 0, 3);
    halves(1);
    // A release right after a ring-out (TailAbandon): the next song's bytes are those of a run where no ring-out was
    // rendered, so only the run with step three has one here, its own bytes left out.
    start(11);
    halves(2);
    Stop();
    --g_s.stop_frame;          // the start is a later frame's: no tail kept
    if (ahead == 3) {
        const std::uint32_t abandoned = a.all_abandoned;
        TailAhead();
        capture->resize(10000);
        check(RenderTail(capture->data(), 10000) == 2500, 6);
        capture->clear();
        Stop();                // Music_Stop at the fade's end: the thread's part is still owed after it
        check(a.pre_owed, 8);
        Quiesce();
        check(a.all_abandoned == abandoned + 1 && !a.pre_owed, 7);
    }
    Stop();
    Release();
    start(11);
    halves(2);
    start(8);                  // once only: its end comes through a half made ahead
    halves(12);
    check(Music_Finished == 1, 4);
    Music_Finished = 0;
    g_song_starts_quiet = 0;
    AheadDrop("the self-test");
    *taken = a.all_taken - taken_before;
    *thrown = a.all_thrown - thrown_before;
    a.on = a.on_caller = a.step2 = a.step3 = false;
    g_test_tails[0] = a.all_tails_whole - whole_before;
    g_test_tails[1] = a.all_tails_part - part_before;
    a.made = a.taken = a.thrown = a.firsts = a.tails = a.tails_whole = a.tails_part = 0;
    a.ms_sum = a.ms_max = a.waited_max = a.copy_max = a.pre_ms_max = a.tail_ms_max = 0.0;
    delete g_s.synth;
    delete g_s.tail;
    g_s.synth = game_synth;
    g_s.tail = game_tail;
    g_s.synth_bank = game_synth_bank;
    g_s.tail_bank = game_tail_bank;
    g_s.tail_on = false;
    g_s.stop_seen = false;
    return ok;
}

// Not inlined: SelfTest's frame is at the frame census's limit.
__attribute__((noinline)) void AheadSelfTest(std::vector<std::uint8_t>* capture, const std::string& base_dir) {
    g_s.dirs.assign(1, base_dir);
    static std::vector<std::uint8_t> in_place, ahead, two, three;
    static std::uint32_t taken[4] = {}, thrown[4] = {};
    g_test_tails[0] = g_test_tails[1] = 0;
    int failed_at = 0;   // 1 a song's load, 2 the tail not kept, 3 no ring-out, 4 the once-only song not ended
    g_test_rests = 0;
    const bool ran = AheadRunCase(0, capture, &in_place, &taken[0], &thrown[0], &failed_at) &&
                     AheadRunCase(1, capture, &ahead, &taken[1], &thrown[1], &failed_at) && g_test_rests == 0 &&
                     AheadRunCase(2, capture, &two, &taken[2], &thrown[2], &failed_at) && g_test_tails[0] == 0 &&
                     g_test_tails[1] == 0 && AheadRunCase(3, capture, &three, &taken[3], &thrown[3], &failed_at);
    std::int64_t energy = 0;
    for (std::size_t i = 0; i + 1 < in_place.size(); i += 2) {
        std::int16_t v;
        std::memcpy(&v, &in_place[i], 2);
        energy += static_cast<std::int64_t>(v) * v;
    }
    // In place nothing is made ahead; made ahead, most halves are taken and the five changes each throw one away.
    // Step two's run has five starts, each first half in two parts, and takes the half begun after the ring-out's render.
    const bool counts = taken[0] == 0 && thrown[0] == 0 && taken[1] >= 8 && thrown[1] >= 5 && taken[2] >= 8 &&
                        thrown[2] >= 5 && g_test_rests == 10 && g_test_tails[0] + g_test_tails[1] == 3;
    if (ran && in_place != three)
        bof3::Fatal("DIV-0087 self-test: the ring-outs' notes made ahead: OTHER BYTES than the run in place (%u bytes "
                    "against %u; %u taken whole, %u in part)",
                    static_cast<unsigned>(three.size()), static_cast<unsigned>(in_place.size()),
                    static_cast<unsigned>(g_test_tails[0]), static_cast<unsigned>(g_test_tails[1]));
    if (!ran || energy <= 0 || !counts || in_place != ahead || in_place != two)
        bof3::Fatal("DIV-0087 self-test: the ring's halves made ahead: the run %s (step %d), %u bytes with sound in them "
                    "%s; made ahead %s (%u taken, %u thrown away); with a first half in two parts %s (%u taken, %u "
                    "thrown away, %u rests)",
                    ran ? "ok" : "WRONG", failed_at, static_cast<unsigned>(in_place.size()), energy > 0 ? "ok" : "WRONG",
                    in_place == ahead ? "the same bytes" : "OTHER BYTES", static_cast<unsigned>(taken[1]),
                    static_cast<unsigned>(thrown[1]), in_place == two ? "the same bytes" : "OTHER BYTES",
                    static_cast<unsigned>(taken[2]), static_cast<unsigned>(thrown[2]), static_cast<unsigned>(g_test_rests));
    bof3::Log("shadow      DIV-0087 self-test: the same run with each stream's first half in two parts - 4,096 samples in "
              "the call and the rest through the job's own write - and a half begun after the ring-out: the same bytes "
              "(%u halves taken, %u thrown away, %u first halves)",
              static_cast<unsigned>(taken[2]), static_cast<unsigned>(thrown[2]), static_cast<unsigned>(g_test_rests));
    bof3::Log("shadow      DIV-0087 self-test: the ring's halves made ahead from copies of the synth - a looping song, one "
              "started over itself with its tail, a half thrown away and rendered again, another size, the other mono "
              "setting, a stop's ring-out and a once-only song's end - give the bytes of the same run rendered in place "
              "(%u bytes): %u halves taken and %u thrown away (on this thread: none starts inside a self-test)",
              static_cast<unsigned>(in_place.size()), static_cast<unsigned>(taken[1]), static_cast<unsigned>(thrown[1]));
    in_place.clear();
    in_place.shrink_to_fit();
    ahead.clear();
    ahead.shrink_to_fit();
    bof3::Log("shadow      DIV-0087 self-test: the same run with each ring-out's notes made ahead from copies after the "
              "stop, one of 10,000 bytes and one of nearly two halves: the same bytes (%u taken with the synths, %u in part "
              "and the synth brought to it unheard; %u halves taken, %u thrown away)",
              static_cast<unsigned>(g_test_tails[0]), static_cast<unsigned>(g_test_tails[1]),
              static_cast<unsigned>(taken[3]), static_cast<unsigned>(thrown[3]));
    two.clear();
    two.shrink_to_fit();
    three.clear();
    three.shrink_to_fit();
}

}  // namespace

void SelfTest() {
    Objects();
    const sound::Callees saved_g = g;
    void* const file = Music_File;
    const int file_size = Music_FileSize, file_loops = Music_FileLoops, loaded = Music_LoadedTrack;
    void* const data = Music_Data;
    void* const decoder = Music_Decoder;
    void* const buffer = Music_Buffer;
    void* const notify = Music_Notify;
    void* const device = Snd_Device;
    const int finished = Music_Finished, loops = Music_Loops;
    const State saved_s = g_s;

    const std::vector<std::uint8_t> bank_bytes = TestBank(), looping = TestSong(7, true), once = TestSong(8, false);
    // a bank of two programs, song 10 on its second, and song 11 back on the
    // one-program bank
    const std::vector<std::uint8_t> big_bytes = TestBank("SELFTST2", 2), on_big = TestSong(10, true, "SELFTST2", 1),
                                    after_big = TestSong(11, true);
    psx::Bank bank, big;
    psx::LoadBank(bank_bytes.data(), bank_bytes.size(), &bank);
    psx::LoadBank(big_bytes.data(), big_bytes.size(), &big);
    psx::MusicSynth* ref = new psx::MusicSynth;  // the oracle, one synth across the songs as g_s.synth is
    ref->LoadBank(bank);
    std::vector<TestFile> files = {{std::string(kTestRoot) + "\\base\\bgm\\007.DAT", &looping, 0},
                                   {std::string(kTestRoot) + "\\base\\bgm\\008.DAT", &once, 0},
                                   {std::string(kTestRoot) + "\\base\\bgm\\bank\\SELFTEST.DAT", &bank_bytes, 0},
                                   {std::string(kTestRoot) + "\\base\\bgm\\010.DAT", &on_big, 0},
                                   {std::string(kTestRoot) + "\\base\\bgm\\011.DAT", &after_big, 0},
                                   {std::string(kTestRoot) + "\\base\\bgm\\bank\\SELFTST2.DAT", &big_bytes, 0}};
    std::vector<std::string> names;
    std::vector<std::uint8_t> capture;
    std::vector<std::int32_t> levels;
    g_files = &files;
    g_names = &names;
    g_capture = &capture;
    g_levels = &levels;
    g_decoders_opened = 0;
    for (auto& v : g_vtable) v = reinterpret_cast<const void*>(&TestUnexpected);
    g_vtable[sound::kSetVolume / 4] = reinterpret_cast<const void*>(&TestSetVolume);

    g.sprintf = TestSprintf;
    g.malloc = TestMalloc;
    g.free = TestFree;
    g.file_open = TestOpen;
    g.file_size = TestSize;
    g.file_read = TestRead;
    g.file_close = TestClose;
    g.music_open_decoder = TestOpenDecoder;
    g.music_create_buffer = TestCreateBuffer;
    Music_File = nullptr;
    Music_Data = nullptr;
    Music_Decoder = nullptr;
    Music_Buffer = nullptr;
    Music_Notify = nullptr;
    Music_LoadedTrack = -1;
    static int device_stand_in;
    Snd_Device = &device_stand_in;  // Music_Start returns at once without one; never called through
    g_s.armed = 1;
    std::memcpy(g_s.root, kTestRoot, sizeof kTestRoot);
    g_s.exists = TestExists;
    g_s.song_file = nullptr;
    g_s.active = false;
    g_s.synth_bank.clear();
    g_s.bank->name.clear();
    g_s.bank_path.clear();
    const std::string base_dir = std::string(kTestRoot) + "\\base\\bgm";
    g_s.dirs = {base_dir};
    g_s.source = 0;
    g_s.stream_dirs.clear();

    // 1. A looping song: loaded, started, the first half by Music_CreateBuffer
    // and five more by Music_Decode in 0x12000-byte calls; equal to one Render.
    const int r7 = Music_LoadFile(7);
    const bool load7 = r7 == 0 && Music_LoadedTrack == 7 && Music_FileLoops == 1 &&
                       Music_FileSize == static_cast<int>(looping.size()) &&
                       std::memcmp(Music_File, looping.data(), looping.size()) == 0;
    Music_Start(Music_File, static_cast<unsigned>(Music_FileSize), Music_FileLoops);
    const bool start7 = Active() && !Music_Decoder && g_decoders_opened == 0 && Music_Loops == 1 && Music_Finished == 0;
    for (int i = 0; i < 5; ++i) {
        const std::size_t at = capture.size();
        capture.resize(at + kHalf);
        Music_Decode(capture.data() + at, static_cast<int>(kHalf));
    }
    const int frames7 = static_cast<int>(capture.size() / 4);
    const std::vector<std::int16_t> ref7 = Reference(ref, looping, frames7);
    long long energy = 0;
    for (std::int16_t v : ref7) energy += static_cast<long long>(v) * v;
    const bool same7 = std::memcmp(capture.data(), ref7.data(), capture.size()) == 0 && energy > 0 && Music_Finished == 0;

    // 2. The buffer's volume by libsnd's law, the synth left at 127.
    Music_Buffer = &g_buffer;
    Music_SetVolume(0.0f);
    Music_SetVolume(63.9f);
    Music_SetVolume(127.0f);
    Music_SetVolume(300.0f);
    Music_Buffer = nullptr;
    const bool volume = levels.size() == 4 && levels[0] == -8415 && levels[1] == -1218 && levels[2] == 0 && levels[3] == 0;

    // 3. A once-only song on the same bank (not read again), started over the
    // looping song's release tails as the game starts one: its end makes
    // Music_Finished with zeros after it, the samples before it the Render's.
    capture.clear();
    const int r8 = Music_LoadFile(8);
    const bool load8 = r8 == 0 && Music_LoadedTrack == 8 && Music_FileLoops == 0 && files[2].opens == 1;
    Music_Start(Music_File, static_cast<unsigned>(Music_FileSize), Music_FileLoops);
    for (int i = 0; i < 12 && !Music_Finished; ++i) {
        const std::size_t at = capture.size();
        capture.resize(at + kHalf);
        Music_Decode(capture.data() + at, static_cast<int>(kHalf));
    }
    const int frames8 = static_cast<int>(capture.size() / 4);
    int cut = -1;
    const std::vector<std::int16_t> ref8 = Reference(ref, once, frames8, &cut);
    const std::int16_t* got8 = reinterpret_cast<const std::int16_t*>(capture.data());
    bool match = cut > 0 && std::memcmp(got8, ref8.data(), static_cast<std::size_t>(cut) * 4) == 0;
    for (std::size_t i = 2 * static_cast<std::size_t>(cut > 0 ? cut : 0); i < 2 * static_cast<std::size_t>(frames8); ++i)
        match = match && got8[i] == 0;
    const bool end8 = Music_Finished == 1 && cut > 0 && cut < frames8 && match;

    // 4. A change of bank to a smaller one on the same synth (the review of
    // 2026-10-10): song 10 on program 1 (tone block 1) of the two-program
    // bank, then song 11 on the one-program bank. Each bank is read for its
    // song, and each song's samples are the oracle's, which changes bank with
    // it. Before LoadBank cleared the voice records, song 11's Play aborted in
    // SsSepSetVol(0, 0) on song 10's voices (block 1, tone 0 of a bank of 16
    // tones).
    const auto change = [&](unsigned track, const std::vector<std::uint8_t>& song, const psx::Bank& want) {
        capture.clear();
        if (Music_LoadFile(track) != 0 || Music_LoadedTrack != static_cast<int>(track)) return false;
        Music_Start(Music_File, static_cast<unsigned>(Music_FileSize), Music_FileLoops);
        for (int i = 0; i < 3; ++i) {
            const std::size_t at = capture.size();
            capture.resize(at + kHalf);
            Music_Decode(capture.data() + at, static_cast<int>(kHalf));
        }
        ref->LoadBank(want);
        const std::vector<std::int16_t> r = Reference(ref, song, static_cast<int>(capture.size() / 4));
        long long e = 0;
        for (std::int16_t v : r) e += static_cast<long long>(v) * v;
        return Active() && e > 0 && std::memcmp(capture.data(), r.data(), capture.size()) == 0;
    };
    const bool to_big = change(10, on_big, big) && files[5].opens == 1;
    const bool to_small = change(11, after_big, bank) && files[2].opens == 2;

    // 4b. DIV-0250, the switch on. (i) Song 11 started again while it plays:
    // the stop is this start's own, in its frame, so the tail is kept - the
    // seam's samples are the oracle's song on a second synth plus the first
    // synth's tail, stopped and rendered on (it has sound in it). The second
    // synth is the game's from here on, and the oracle's. (ii) The song
    // stopped a frame before the start: the seam's samples are the oracle's
    // stopped and run out first - it ran, ended inside the limit, and no
    // voice sounds when the song goes in.
    const auto starts11 = [&] {
        capture.clear();
        const bool ok = Music_LoadFile(11) == 0 && Music_LoadedTrack == 11;
        Music_Start(Music_File, static_cast<unsigned>(Music_FileSize), Music_FileLoops);
        for (int i = 0; i < 3; ++i) {
            const std::size_t at = capture.size();
            capture.resize(at + kHalf);
            Music_Decode(capture.data() + at, static_cast<int>(kHalf));
        }
        return ok;
    };
    g_song_starts_quiet = 1;
    bool tail_kept = starts11() && g_s.tail != nullptr;
    long long tail_energy = 0;
    psx::MusicSynth* const ref_tail = ref;
    {
        const int frames = static_cast<int>(capture.size() / 4);
        ref_tail->Stop();
        ref = new psx::MusicSynth;
        ref->LoadBank(bank);
        std::vector<std::int16_t> r = Reference(ref, after_big, frames);
        std::vector<std::int16_t> t(r.size());
        ref_tail->SetMono(Mono());
        ref_tail->Render(t.data(), frames);
        for (std::size_t i = 0; i < r.size(); ++i) {
            tail_energy += static_cast<long long>(t[i]) * t[i];
            const int sum = r[i] + t[i];
            r[i] = static_cast<std::int16_t>(sum > 32767 ? 32767 : sum < -32768 ? -32768 : sum);
        }
        tail_kept = tail_kept && tail_energy > 0 && std::memcmp(capture.data(), r.data(), capture.size()) == 0;
    }
    Stop();
    --g_s.stop_frame;  // the stop was a frame ago
    bool quiet_start = starts11();
    g_song_starts_quiet = 0;
    const std::uint64_t ran_out = ref->StopAndRunOut(kRunOutMax);
    const bool voices_off = !ref->Sounding();
    {
        const std::vector<std::int16_t> r = Reference(ref, after_big, static_cast<int>(capture.size() / 4));
        quiet_start = quiet_start && !g_s.tail_on && ran_out > 0 && ran_out < kRunOutMax && voices_off &&
                      std::memcmp(capture.data(), r.data(), capture.size()) == 0;
    }

    // 5. A track the cache lacks, and BOF3X_MUSIC=mp3: the MP3's names, the
    // cache's song untouched.
    names.clear();
    const int r9 = Music_LoadFile(9);
    const bool fallback = r9 == -1 && Opened("BGM\\009.DAT") && Opened("BGM\\009N.DAT") && Music_LoadedTrack == 11;
    names.clear();
    g_s.armed = 0;
    const int r7b = Music_LoadFile(7);
    const bool mp3 = r7b == -1 && Opened("BGM\\007.DAT") && Opened("BGM\\007N.DAT") && files[0].opens == 1;

    // 6. DIV-0092's resume on the sequenced path. On a synth of its own (so
    // the oracle's history is the same: nothing before), a looping song on a
    // bank without reverb - FastForward clears the reverb unit, the one part
    // of the SPU it does not step - pending at a sample where two notes sound
    // (tick 66 of 96): Music_Start fast-forwards to it, and what Music_Decode
    // renders from there is the oracle's render from the top at that sample,
    // bit for bit. A once-only song pending past its end is run to its end
    // and started again from the top (the oracle does the same).
    // And Fold on a synth after six seconds of the song (a loop a second): a
    // point past the last jump goes back by whole periods into the first loop.
    const std::vector<std::uint8_t> dry_bytes = TestBank("SELFTST3", 1, false), dry_song = TestSong(12, true, "SELFTST3"),
                                    dry_once = TestSong(13, false, "SELFTST3");
    files.push_back({std::string(kTestRoot) + "\\base\\bgm\\012.DAT", &dry_song, 0});
    files.push_back({std::string(kTestRoot) + "\\base\\bgm\\013.DAT", &dry_once, 0});
    files.push_back({std::string(kTestRoot) + "\\base\\bgm\\bank\\SELFTST3.DAT", &dry_bytes, 0});
    g_s.armed = 1;
    psx::Bank dry;
    psx::LoadBank(dry_bytes.data(), dry_bytes.size(), &dry);
    psx::MusicSynth* const game_synth = g_s.synth;
    const std::string game_synth_bank = g_s.synth_bank;
    const auto resumed = [&](unsigned track, const std::vector<std::uint8_t>& song, std::uint32_t at, std::uint32_t expect,
                             std::int64_t* energy_out, int ahead = 0) {
        g_s.synth = new psx::MusicSynth;
        g_s.synth_bank.clear();
        capture.clear();
        bool ok = true;
        if (ahead) {
            // D447: the resume made ahead (on this thread: the self-test may
            // run where a thread cannot start), as Remember asks for it while
            // the song plays; Music_Start's FastForward must then take it.
            ok = Music_LoadFile(track) == 0;
            Music_Start(Music_File, static_cast<unsigned>(Music_FileSize), Music_FileLoops);
            const std::uint32_t taken = g_prepared_taken, kept = g_prepared_kept;
            // 2: from the state Music_Start kept before the ring's first half, rendered to the sample (no thread).
            Prepare(track, at, at, ahead == 1);
            ok = ok && g_prepared_taken == taken &&
                 (ahead == 2 ? g_prepared.live == (expect == at) && g_prepared_kept == kept + (expect == at ? 1u : 0u) : g_prepared.live);
            capture.clear();
        }
        const std::uint32_t taken_before = g_prepared_taken;
        music_resume::Pend(track, at);
        ok = ok && Music_LoadFile(track) == 0;
        Music_Start(Music_File, static_cast<unsigned>(Music_FileSize), Music_FileLoops);
        for (int i = 0; i < 2; ++i) {
            const std::size_t n = capture.size();
            capture.resize(n + kHalf);
            Music_Decode(capture.data() + n, static_cast<int>(kHalf));
        }
        psx::MusicSynth* const oracle = new psx::MusicSynth;
        oracle->LoadBank(dry);
        if (expect != at) {
            // asked past the end: the seam's synth ran the song to its end
            // without a sample, then started it again - so the oracle's does,
            // and its render from the top follows on the same synth
            psx::Song parsed;
            psx::LoadSong(song.data(), song.size(), &parsed);
            oracle->SetMono(Mono());
            oracle->Play(parsed, 1, 1);
            oracle->SetVolume(127, 127);
            ok = ok && !oracle->FastForward(at);
        }
        const int frames = static_cast<int>(expect + capture.size() / 4);
        const std::vector<std::int16_t> r = Reference(oracle, song, frames);
        long long e = 0;
        for (std::size_t i = 2 * static_cast<std::size_t>(expect); i < r.size(); ++i) e += static_cast<long long>(r[i]) * r[i];
        *energy_out = e;
        // Not compared where no state was taken (2, past the end): the seam's synth has played the song once
        // by then, and the oracle's is new. That start is the one with nothing made ahead, compared above.
        const bool compared = !(ahead == 2 && expect != at);
        ok = ok && Active() &&
             (!compared || std::memcmp(capture.data(), r.data() + 2 * static_cast<std::size_t>(expect), capture.size()) == 0);
        ok = ok && g_prepared_taken == taken_before + (ahead == 1 || (ahead == 2 && expect == at) ? 1u : 0u);
        delete oracle;
        delete g_s.synth;
        g_s.synth = game_synth;
        return ok;
    };
    const std::uint32_t mid = 44100u * 66 / 96;
    std::int64_t resume_energy = 0, past_energy = 0;
    const bool resume_mid = resumed(12, dry_song, mid, mid, &resume_energy) && resume_energy > 0;
    const bool resume_past = resumed(13, dry_once, 44100u * 30, 0, &past_energy) && past_energy > 0;
    static std::int64_t ahead_energy, ahead_past_energy;   // static: the frame census holds this function's frame
    ahead_energy = ahead_past_energy = 0;
    const int mode_was = g_resume_mode;
    g_resume_mode = static_cast<int>(ResumeMode::kThread);
    const bool resume_ahead = resumed(12, dry_song, mid, mid, &ahead_energy, 1) && ahead_energy == resume_energy &&
                              resumed(13, dry_once, 44100u * 30, 0, &ahead_past_energy, 1) && ahead_past_energy == past_energy;
    if (!resume_ahead) bof3::Fatal("D447 self-test: the resume made ahead is not the resume made at the song's start");
    // The same two from a kept state (BOF3X_RESUME=state, the default): the song goes on from the copy, which
    // for this bank with no reverb is the render from the top, bit for bit.
    g_resume_mode = static_cast<int>(ResumeMode::kState);
    ahead_energy = ahead_past_energy = 0;
    if (!(resumed(12, dry_song, mid, mid, &ahead_energy, 2) && ahead_energy == resume_energy))
        bof3::Fatal("D447 self-test: the resume from a kept state is not the resume made at the song's start");
    // A once-only song asked past its end: no state is taken for it, and the start is as it was.
    if (!(resumed(13, dry_once, 44100u * 30, 0, &ahead_past_energy, 2) && ahead_past_energy == past_energy))
        bof3::Fatal("D447 self-test: a once-only song asked past its end had a kept state taken for it");
    g_resume_mode = mode_was;
    g_s.synth = game_synth;
    g_s.synth_bank = game_synth_bank;
    psx::MusicSynth* const looper = new psx::MusicSynth;
    looper->LoadBank(dry);
    (void)Reference(looper, dry_song, 44100 * 6);
    g_s.synth = looper;
    const std::uint64_t first_jump = looper->FirstLoopJumpSample(), last_jump = looper->LastLoopJumpSample();
    const int jumps = looper->LoopJumps();
    const std::uint64_t period = jumps >= 2 ? (last_jump - first_jump) / static_cast<std::uint64_t>(jumps - 1) : 0;
    const std::uint32_t far_point = static_cast<std::uint32_t>(last_jump + 1234), near_point = static_cast<std::uint32_t>(first_jump / 2);
    const std::uint32_t folded = Fold(far_point);
    const bool fold = jumps >= 4 && period > 40000 && period < 48000 && folded >= first_jump &&
                      folded < first_jump + period && (far_point - folded) % period == 0 && Fold(near_point) == near_point;
    g_s.synth = game_synth;
    delete looper;

    // 7. DIV-0109, a layer's bgm (BOF3X_OPT naming it): song 7 is in the layer as
    // well as in base\bgm, on a bank of the same name in the layer's own
    // bank\ (the bank without reverb, under base's name) - the layer's song
    // and the layer's bank are read and played, the oracle's on that bank;
    // base's 007.DAT not opened (base first would open it). Then song 11,
    // which only base has, on base's SELFTEST: the bank held bears the same
    // name, and a seam that kept a bank by its name (as before DIV-0109) would
    // play the layer's - base's must be read again and the samples be the
    // oracle's on it. Then song 10, base's on its own bank.
    const std::vector<std::uint8_t> lay_bank = TestBank("SELFTEST", 1, false), lay_song = TestSong(7, true, "SELFTEST");
    const std::string lay_dir = std::string(kTestRoot) + "\\opt\\lay-m\\bgm";
    files.push_back({lay_dir + "\\007.DAT", &lay_song, 0});
    files.push_back({lay_dir + "\\bank\\SELFTEST.DAT", &lay_bank, 0});
    const std::size_t lay_song_at = files.size() - 2, lay_bank_at = files.size() - 1;
    psx::Bank lay;
    psx::LoadBank(lay_bank.data(), lay_bank.size(), &lay);
    g_s.dirs = {lay_dir, base_dir};
    names.clear();
    const unsigned base7_opens = files[0].opens;
    const bool layer_song = change(7, lay_song, lay) && files[lay_song_at].opens == 1 && files[lay_bank_at].opens == 1 &&
                            files[0].opens == base7_opens && g_s.song_from == "opt\\lay-m\\bgm";
    const unsigned big_opens = files[5].opens, small_opens = files[2].opens;
    // song 11 names SELFTEST: base's, read again, not the layer's of the same name
    const bool layer_name_twin = change(11, after_big, bank) && files[2].opens == small_opens + 1 &&
                                 files[lay_bank_at].opens == 1 && g_s.song_from == "base\\bgm";
    const bool layer_under = change(10, on_big, big) && files[5].opens == big_opens + 1 && g_s.song_from == "base\\bgm";

    // 8. DIV-0150. The PC's MP3s first: song 10's MP3 names are opened before
    // the cache's (neither MP3 is there, so the cache's song is loaded after
    // them). The PSP's first: the layer's song 7 over base's. The streams: the
    // first directory with the file, the install's SND\ as "" (the caller's
    // own name), and the first choice's path when none has it.
    g_s.source = 'c';
    g_s.dirs = {base_dir, lay_dir};
    names.clear();
    const int r10 = Music_LoadFile(10);
    const bool pc_first = r10 == 0 && names.size() == 3 && names[0] == "BGM\\010.DAT" && names[1] == "BGM\\010N.DAT" &&
                          names[2] == base_dir + "\\010.DAT" && Music_LoadedTrack == 10;
    g_s.source = 'p';
    g_s.dirs = {lay_dir, base_dir};
    names.clear();
    const bool psp_first = change(7, lay_song, lay) && !Opened("BGM\\007.DAT") && g_s.song_from == "opt\\lay-m\\bgm";
    const std::vector<std::uint8_t> jingle(16, 0);
    const std::string snd_dir = std::string(kTestRoot) + "\\base\\snd";
    files.push_back({snd_dir + "\\ABC.DAT", &jingle, 0});
    files.push_back({"SND\\DEF.DAT", &jingle, 0});
    char sp[kPathMax + 1];
    g_s.stream_dirs = {snd_dir, std::string()};
    const bool stream_cache = StreamPath("ABC", sp, sizeof sp) && snd_dir + "\\ABC.DAT" == sp;
    const bool stream_install = StreamPath("DEF", sp, sizeof sp) && sp[0] == 0;
    const bool stream_none = StreamPath("GHI", sp, sizeof sp) && snd_dir + "\\GHI.DAT" == sp;
    g_s.stream_dirs = {std::string(), snd_dir};
    const bool stream_pc = StreamPath("DEF", sp, sizeof sp) && sp[0] == 0 && StreamPath("ABC", sp, sizeof sp) &&
                           snd_dir + "\\ABC.DAT" == sp;
    g_s.source = 0;
    const bool stream_legacy = !StreamPath("ABC", sp, sizeof sp);

    // 9. The ring's halves made ahead, against the same run in place (its own Fatal and line).
    AheadSelfTest(&capture, base_dir);

    Music_Release();
    const bool released = !Active() && !Music_Data;
    delete ref;
    delete ref_tail;
    std::free(Music_File);

    g = saved_g;
    Music_File = file;
    Music_FileSize = file_size;
    Music_FileLoops = file_loops;
    Music_LoadedTrack = loaded;
    Music_Data = data;
    Music_Decoder = decoder;
    Music_Buffer = buffer;
    Music_Notify = notify;
    Snd_Device = device;
    Music_Finished = finished;
    Music_Loops = loops;
    g_s.armed = saved_s.armed;
    std::memcpy(g_s.root, saved_s.root, sizeof g_s.root);
    g_s.dirs = saved_s.dirs;
    g_s.source = saved_s.source;
    g_s.stream_dirs = saved_s.stream_dirs;
    g_s.exists = saved_s.exists;
    g_s.song_file = saved_s.song_file;
    g_s.song_size = saved_s.song_size;
    g_s.track = saved_s.track;
    g_s.active = saved_s.active;
    g_s.synth_bank.clear();  // the synth holds the test's bank: the game's first song loads its own
    g_s.tail_bank.clear();   // so does the second synth, which case 4b made
    g_s.tail_on = false;
    g_s.stop_seen = false;
    g_s.bank->name.clear();
    g_s.bank_path.clear();
    g_s.song_from = saved_s.song_from;
    g_files = nullptr;
    g_names = nullptr;
    g_capture = nullptr;
    g_levels = nullptr;

    if (!load7 || !start7 || !same7 || !volume || !load8 || !end8 || !to_big || !to_small || !fallback || !mp3 ||
        !released || !resume_mid || !resume_past || !fold)
        bof3::Fatal("DIV-0092 resume (sequenced): at sample %u %s, past a once-only end %s, fold %s (%d jumps, period "
                    "%llu); DIV-0087 self-test: looping song load %s start %s samples %s; volume %s; once-only load %s end %s "
                    "(cut at %d of %d); to a larger bank %s, back to a smaller %s; missing track %s; mp3 switch %s; "
                    "release %s",
                    mid, resume_mid ? "ok" : "WRONG", resume_past ? "ok" : "WRONG", fold ? "ok" : "WRONG", jumps,
                    static_cast<unsigned long long>(period), load7 ? "ok" : "WRONG", start7 ? "ok" : "WRONG", same7 ? "ok" : "WRONG", volume ? "ok" : "WRONG",
                    load8 ? "ok" : "WRONG", end8 ? "ok" : "WRONG", cut, frames8, to_big ? "ok" : "WRONG",
                    to_small ? "ok" : "WRONG", fallback ? "ok" : "WRONG", mp3 ? "ok" : "WRONG", released ? "ok" : "WRONG");
    if (!tail_kept || !quiet_start)
        bof3::Fatal("DIV-0250 self-test: a song started over a playing one, its tail kept and mixed from a second "
                    "synth %s (the tail's energy %lld); a song started a frame after the stop, the oracle's stopped and "
                    "run out first %s (ran %llu samples, wanted above 0 and below %llu; a voice still sounding: %s)",
                    tail_kept ? "ok" : "WRONG", tail_energy, quiet_start ? "ok" : "WRONG",
                    static_cast<unsigned long long>(ran_out), static_cast<unsigned long long>(kRunOutMax),
                    voices_off ? "none" : "one");
    bof3::Log("shadow      DIV-0250 self-test: a song started over a playing one equals the oracle's song on a second "
              "synth plus the first's tail; a song started a frame after the stop equals the oracle's stopped and run "
              "out first (%llu samples), no voice sounding when it goes in",
              static_cast<unsigned long long>(ran_out));
    if (!layer_song || !layer_name_twin || !layer_under)
        bof3::Fatal("DIV-0109 self-test: a layer's song and bank %s; a base song on a bank named as the layer's %s; a base "
                    "song under the layer %s",
                    layer_song ? "ok" : "WRONG", layer_name_twin ? "ok" : "WRONG", layer_under ? "ok" : "WRONG");
    bof3::Log("shadow      DIV-0109 self-test: a named layer's song and its own bank played before base\\bgm's, equal to "
              "the oracle's; a base song on a bank bearing the layer bank's name read from base again; a song only "
              "base has from base");
    if (!pc_first || !psp_first || !stream_cache || !stream_install || !stream_none || !stream_pc || !stream_legacy)
        bof3::Fatal("DIV-0150 self-test: the PC's MP3s tried first %s; the PSP's song first %s; a stream from the cache "
                    "%s, from the install %s, in neither %s, the install first %s, no source chosen %s",
                    pc_first ? "ok" : "WRONG", psp_first ? "ok" : "WRONG", stream_cache ? "ok" : "WRONG",
                    stream_install ? "ok" : "WRONG", stream_none ? "ok" : "WRONG", stream_pc ? "ok" : "WRONG",
                    stream_legacy ? "ok" : "WRONG");
    bof3::Log("shadow      DIV-0150 self-test: the PC's MP3 names opened before the cache's song; the PSP's song before "
              "the PlayStation's; the streams from the first place that has the file");
    bof3::Log("shadow      DIV-0087 self-test: a synthetic looping song through Music_LoadFile / Music_Start / "
              "Music_Decode, %d samples equal to one MusicSynth::Render; the buffer volume by libsnd's law; a once-only "
              "song ended at sample %d with Music_Finished and zeros after, its bank kept; a song on a two-program "
              "bank, then one on the one-program bank, each equal to the oracle's; the MP3 names for a missing track "
              "and under BOF3X_MUSIC=mp3",
              frames7, cut);
    bof3::Log("shadow      DIV-0092 resume self-test (sequenced path): a looping song pending at sample %u fast-forwarded "
              "by Music_Start, its next %u samples equal to the oracle's render from the top; a once-only song pending "
              "past its end run to it and started again from the top; a point %llu samples on folded to %u (%d loop jumps, period %llu samples)",
              mid, 3 * kHalf / 4, static_cast<unsigned long long>(far_point), folded, jumps,
              static_cast<unsigned long long>(period));
}

}  // namespace music_seq
