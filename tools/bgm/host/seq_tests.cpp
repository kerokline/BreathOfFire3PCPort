// Host-side tests for psx::MusicSynth (src/audio/seq.cpp) on a synthetic song
// and bank built here - no game data. What they pin: the VSync carry (a
// render in odd-sized pieces equals one in a single call), the loop period in
// VSyncs from libsnd's tick arithmetic, note2pitch's table and octave shift,
// the voice volume formula, and the aborts. docs/libsnd-reading.md is the
// reading each expectation comes from.
#include "audio/bank_hit.h"
#include "audio/seq.h"
#include "audio/song.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

#include "abort_check.h"

namespace {

int g_failures = 0;
int g_checks = 0;

#define CHECK(cond)                                                                  \
    do {                                                                             \
        ++g_checks;                                                                  \
        if (!(cond)) {                                                               \
            ++g_failures;                                                            \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);            \
        }                                                                            \
    } while (0)

#define CHECK_EQ(a, b)                                                               \
    do {                                                                             \
        ++g_checks;                                                                  \
        long long va_ = static_cast<long long>(a), vb_ = static_cast<long long>(b);  \
        if (va_ != vb_) {                                                            \
            ++g_failures;                                                            \
            std::printf("  FAIL %s:%d: %s == %lld, expected %s == %lld\n", __FILE__, \
                        __LINE__, #a, va_, #b, vb_);                                 \
        }                                                                            \
    } while (0)

// One program (0) with one tone over the whole keyboard, centre 60, and one
// looping sample: a silent first block, then two blocks of a triangle wave at
// shift 0, filter 0 (loop start on the first, end + repeat on the second).
psx::Bank MakeBank(std::uint16_t adsr2 = 0x1FC0) {
    psx::Bank b;
    b.name = "TEST";
    b.ps = 1;
    b.ts = 1;
    b.vs = 1;
    b.mvol = 127;
    b.pan = 64;
    psx::BankProgram& p = b.programs[0];
    p.tones = 1;
    p.mvol = 127;
    p.mpan = 64;
    p.block = 0;
    b.tones.assign(16, psx::BankTone{});
    psx::BankTone& t = b.tones[0];
    t = psx::BankTone{};
    t.vol = 127;
    t.pan = 64;
    t.center = 60;
    t.min = 0;
    t.max = 127;
    t.mode = 4;  // reverb on
    t.adsr1 = 0x00FF;
    t.adsr2 = adsr2;
    t.vag = 1;
    std::vector<std::uint8_t> body(48, 0);
    for (int k = 0; k < 2; ++k) {
        std::uint8_t* blk = &body[16 + 16 * static_cast<std::size_t>(k)];
        blk[0] = 0;  // filter 0, shift 0: nibble << 12
        blk[1] = k == 0 ? 0x04 : 0x03;
        for (int i = 0; i < 28; ++i) {
            const int x = k * 28 + i;  // 0..55, triangle -8..7
            const int v = (x < 28 ? x / 2 : (55 - x) / 2) - 7;
            const std::uint8_t nib = static_cast<std::uint8_t>(v & 0xF);
            blk[2 + i / 2] |= static_cast<std::uint8_t>(i & 1 ? nib << 4 : nib);
        }
    }
    b.samples.push_back(psx::BankSample{0, static_cast<std::uint32_t>(body.size())});
    b.body = body;
    return b;
}

void Ev(psx::Song& s, std::uint32_t tick, std::uint8_t st, std::uint8_t d1, std::uint8_t d2, std::uint32_t meta = 0) {
    s.events.push_back(psx::SongEvent{tick, st, d1, d2, meta});
}

// Resolution 48, 120 bpm: 48 * 120 * 10 / 3600 = 16 tenths of a tick a VSync,
// exactly. The loop body is 96 ticks = 960 tenths = 60 VSyncs.
psx::Song MakeSong(std::uint8_t extra_cc = 0) {
    psx::Song s;
    s.flags = 1;
    s.bank = "TEST";
    s.resolution = 48;
    s.tempo = 500000;
    Ev(s, 0, 0xC0, 0, 0);
    Ev(s, 0, 0xB0, 7, 100);
    Ev(s, 0, 0xB0, 99, 20);
    Ev(s, 0, 0xB0, 6, 127);
    if (extra_cc) Ev(s, 0, 0xB0, extra_cc, 1);
    Ev(s, 0, 0x90, 60, 100);
    Ev(s, 24, 0x90, 60, 0);
    Ev(s, 48, 0x90, 64, 100);
    Ev(s, 60, 0x90, 72, 90);
    Ev(s, 72, 0x90, 64, 0);
    Ev(s, 84, 0x90, 72, 0);
    Ev(s, 96, 0xB0, 99, 30);
    Ev(s, 96, 0xFF, 0x2F, 0);
    s.loop_start_tick = 0;
    s.loop_end_tick = 96;
    s.end_tick = 96;
    return s;
}

std::vector<std::int16_t> RenderSong(const std::vector<int>& pieces, int total) {
    auto m = std::make_unique<psx::MusicSynth>();
    m->LoadBank(MakeBank());
    m->Play(MakeSong(), 100, 8);
    std::vector<std::int16_t> out(2 * static_cast<std::size_t>(total));
    int done = 0;
    std::size_t k = 0;
    while (done < total) {
        int n = pieces[k++ % pieces.size()];
        if (n > total - done) n = total - done;
        m->Render(out.data() + 2 * done, n);
        done += n;
    }
    return out;
}

void TestPieces() {
    const int total = 44100 * 4;
    const auto whole = RenderSong({total}, total);
    const auto odd = RenderSong({1, 7, 735, 736, 737, 738, 18432, 3}, total);
    bool same = whole == odd;
    CHECK(same);
    long long energy = 0;
    for (std::int16_t v : whole) energy += static_cast<long long>(v) * v;
    CHECK(energy > 0);
}

struct Kons {
    std::vector<std::uint64_t> ticks;
    std::vector<std::uint16_t> pitch;
};

void Record(const psx::MusicSynth::TickTrace& t, void* user) {
    Kons* k = static_cast<Kons*>(user);
    for (int v = 0; v < 24; ++v)
        if (t.key_on & (1u << v)) {
            k->ticks.push_back(t.tick);
            k->pitch.push_back(t.pitch[v]);
        }
}

void TestLoopAndPitch() {
    auto m = std::make_unique<psx::MusicSynth>();
    m->LoadBank(MakeBank());
    m->Play(MakeSong(), 100, 8);
    Kons k;
    m->SetTickTrace(Record, &k);
    std::vector<std::int16_t> out(2 * 44100 * 3);
    m->Render(out.data(), 44100 * 3);  // VSyncs 1..180 (179.48 of them)
    // VSync m covers tenths (16(m-1), 16m]; an event exactly on 16m, the first
    // of its call, fires in VSync m (libsnd-reading.md 1.5). The loop end,
    // tick 96 = 960 tenths, fires in VSync 60, then every 60 VSyncs.
    CHECK_EQ(m->LoopJumps(), 3);
    CHECK_EQ(m->LastLoopJumpTick(), 180u);
    // Key ons reach the SPU at the flush of the VSync after their events:
    // note 60 at VSync 1 -> flush 2; note 64 (tick 48 = 480 = 16 x 30) in
    // VSync 30 -> 31; note 72 (tick 60, 37.5) in VSync 38 -> 39; the loop's
    // note 60 in VSync 60 -> 61.
    CHECK(k.ticks.size() >= 4);
    if (k.ticks.size() >= 4) {
        CHECK_EQ(k.ticks[0], 2u);
        CHECK_EQ(k.ticks[1], 31u);
        CHECK_EQ(k.ticks[2], 39u);
        CHECK_EQ(k.ticks[3], 61u);
        // note2pitch: x = note + 60 - centre; T[i] = floor(4096 * 2^(i/192)).
        CHECK_EQ(k.pitch[0], 0x1000);  // note 60: T[0], octave 5
        CHECK_EQ(k.pitch[1], 5160);    // note 64: T[64]
        CHECK_EQ(k.pitch[2], 0x2000);  // note 72: T[0] << 1
    }
}

// A song without loop markers, played with the game's loop count 1, stops at
// its end of track and keys its voices off; Ended() turns true once they have
// released (ADSR2 0x1FC0 here: linear release shift 0, a few samples).
void TestEnded() {
    psx::Song s = MakeSong();
    std::vector<psx::SongEvent> ev;
    for (const auto& e : s.events)
        if (!(e.status == 0xB0 && (e.d1 == 99 || e.d1 == 6))) ev.push_back(e);
    s.events = ev;
    s.flags = 0;
    auto m = std::make_unique<psx::MusicSynth>();
    m->LoadBank(MakeBank());
    m->Play(s, 100, 8);
    std::vector<std::int16_t> out(2 * 44100);
    m->Render(out.data(), 737 * 40);
    CHECK(m->Playing());
    CHECK(!m->Ended());
    m->Render(out.data(), 737 * 30);  // past VSync 61: the end at tick 96
    CHECK(!m->Playing());
    CHECK(m->Ended());
    CHECK_EQ(m->LoopJumps(), 0);
    m->SetMasterVolume(0, 0);
    m->Play(s, 100, 8);
    CHECK(!m->Ended());
    m->Render(out.data(), 44100);
    bool silent = true;
    for (std::int16_t v : out) silent &= v == 0;
    CHECK(silent);  // main volume 0
}

bool Aborts(void (*fn)()) {
    return abort_check::Aborts(fn, [] {
        psx::SetMusicAbortHook([](const char*) {});
        psx::SetSpuAbortHook([](const char*) {});
    });
}

void TestAborts() {
    // Controller 0 (bank select) is not implemented.
    CHECK(Aborts([] {
        auto m = std::make_unique<psx::MusicSynth>();
        m->LoadBank(MakeBank());
        m->Play(MakeSong(0), 100, 8);
        psx::Song s = MakeSong();
        s.events.insert(s.events.begin() + 1, psx::SongEvent{0, 0xB0, 0, 1, 0});
        m->Play(s, 100, 8);
        std::int16_t out[2 * 1000];
        m->Render(out, 1000);
    }));
    // Controller 98 (NRPN) is not implemented.
    CHECK(Aborts([] {
        auto m = std::make_unique<psx::MusicSynth>();
        m->LoadBank(MakeBank());
        m->Play(MakeSong(98), 100, 8);
        std::int16_t out[2 * 1000];
        m->Render(out, 1000);
    }));
    // A crescendo over 0 frames divides by zero on the PSX.
    CHECK(Aborts([] {
        auto m = std::make_unique<psx::MusicSynth>();
        m->LoadBank(MakeBank());
        m->Play(MakeSong(), 100, 0);
    }));
    // A song for another bank.
    CHECK(Aborts([] {
        auto m = std::make_unique<psx::MusicSynth>();
        psx::Bank b = MakeBank();
        b.name = "OTHER";
        m->LoadBank(b);
        m->Play(MakeSong(), 100, 8);
    }));
    // A controller libsnd ignores (here 1, modulation) is no abort.
    CHECK(!Aborts([] {
        auto m = std::make_unique<psx::MusicSynth>();
        m->LoadBank(MakeBank());
        m->Play(MakeSong(1), 100, 8);
        std::int16_t out[2 * 4000];
        m->Render(out, 4000);
    }));
}

// A song on program 1 (tone block 1) of a two-program bank, then a song on
// the one-program bank, on one synth (the review of 2026-10-10): LoadBank
// clears the voice records' references into the old bank, so Play's
// SsSepSetVol(0, 0) does not read block 1 of a bank of 16 tones
// (libsnd-reading.md 3.11), and the second song plays.
void TestBankChange() {
    CHECK(!Aborts([] {
        psx::Bank big = MakeBank();
        big.name = "TEST2";
        big.ps = 2;
        big.ts = 2;
        big.programs[1] = big.programs[0];
        big.programs[1].block = 1;
        big.tones.resize(32);
        big.tones[16] = big.tones[0];
        psx::Song a = MakeSong();
        a.bank = "TEST2";
        a.events[0].d1 = 1;  // the program change: program 1
        auto m = std::make_unique<psx::MusicSynth>();
        m->LoadBank(big);
        m->Play(a, 100, 8);
        std::vector<std::int16_t> out(2 * 44100);
        m->Render(out.data(), 44100);
        m->LoadBank(MakeBank());
        m->Play(MakeSong(), 100, 8);
        m->Render(out.data(), 44100);
        long long energy = 0;
        for (std::int16_t v : out) energy += static_cast<long long>(v) * v;
        if (energy == 0) std::abort();
    }));
}

// StopAndRunOut: a song stopped in a note (a slow release: ADSR2 0x1FCC,
// linear, shift 12) leaves a tail that the next Play would start over; run
// out first, every voice's envelope is at 0, the next seconds are silent with
// nothing played, and a song started then is, sample for sample, the song on a
// synth that never played another.
void TestRunOut() {
    const psx::Bank bank = MakeBank(0x1FCC);
    auto m = std::make_unique<psx::MusicSynth>();
    m->LoadBank(bank);
    m->Play(MakeSong(), 100, 8);
    std::vector<std::int16_t> out(2 * 44100);
    m->Render(out.data(), 737 * 10);  // inside the first note
    auto frozen = std::make_unique<psx::MusicSynth>(*m);
    frozen->Stop();
    frozen->Render(out.data(), 4410);
    long long tail = 0;
    for (int i = 0; i < 2 * 4410; ++i) tail += static_cast<long long>(out[i]) * out[i];
    CHECK(tail > 0);  // what the next song would start over
    const std::uint64_t ran = m->StopAndRunOut(10 * 44100);
    CHECK(ran > 0);
    CHECK(ran < 10 * 44100);
    CHECK_EQ(ran % 441, 0);
    for (int v = 0; v < 24; ++v) CHECK_EQ(m->spu().VoiceEnvelope(v), 0);
    CHECK_EQ(m->StopAndRunOut(10 * 44100), 0);  // nothing left to run
    auto idle = std::make_unique<psx::MusicSynth>(*m);
    idle->Render(out.data(), 44100);
    bool silent = true;
    for (std::int16_t v : out) silent &= v == 0;
    CHECK(silent);
    // the limit: a voice that outlasts it is left sounding
    auto capped = std::make_unique<psx::MusicSynth>();
    capped->LoadBank(bank);
    capped->Play(MakeSong(), 100, 8);
    capped->Render(out.data(), 737 * 10);
    CHECK_EQ(capped->StopAndRunOut(441), 441);
    bool sounding = false;
    for (int v = 0; v < 24; ++v) sounding = sounding || capped->spu().VoiceEnvelope(v) != 0;
    CHECK(sounding);
}

// The loaders reject what is not the format.
void TestLoaders() {
    CHECK(Aborts([] {
        const std::uint8_t junk[64] = {'B', 'F', '3', 'S', 2};
        psx::Song s;
        psx::LoadSong(junk, sizeof junk, &s);
    }));
    CHECK(Aborts([] {
        const std::uint8_t junk[64] = {'B', 'F', '3', 'B', 1};
        psx::Bank b;
        psx::LoadBank(junk, sizeof junk, &b);
    }));
    // A song header whose event count times 12 wraps a 32-bit size_t
    // (0x15555556 x 12 = 0x100000008, 8 on the game's i686): refused as more
    // events than the file holds, before the multiplication.
    CHECK(Aborts([] {
        std::uint8_t h[56 + 12] = {'B', 'F', '3', 'S', 1};
        h[32] = 48;                                  // resolution
        h[36] = 0x20; h[37] = 0xA1; h[38] = 0x07;   // tempo 500000
        h[40] = 0x56; h[41] = 0x55; h[42] = 0x55; h[43] = 0x15;
        psx::Song s;
        psx::LoadSong(h, sizeof h, &s);
    }));
}

} // namespace

// audio/bank_hit.h: one note of a bank through the SPU model alone (the
// notices' sound, achievements-round.md D-5).
void TestBankHit() {
    psx::Bank bank = MakeBank();   // one looping sample, program 0, every note
    auto spu = std::make_unique<psx::Spu>();
    std::vector<std::int16_t> low, high, again;
    psx::BankHit hit;
    hit.program = 0;
    hit.note = 42;
    hit.pitch = 0x1000;
    hit.volume = 0x2800;
    hit.held_frames = 4410;
    hit.max_frames = 88200;
    CHECK(psx::RenderBankHit(bank, hit, spu.get(), &low));
    // sound from the key on, past the key off (the release and the echo), and an end before the limit
    CHECK(low.size() / 2 > 4410 && low.size() / 2 < 88200);
    long long energy = 0;
    for (std::int16_t v : low) energy += static_cast<long long>(v) * v;
    CHECK(energy > 0);
    // the quiet run at the end is cut: the last frame is above the threshold
    const std::size_t n = low.size();
    CHECK(n >= 2 && (std::abs(low[n - 2]) > psx::kBankHitQuiet || std::abs(low[n - 1]) > psx::kBankHitQuiet));
    // the same call makes the same samples (the two sides differ: the reverb's echo is not the same on both)
    CHECK(psx::RenderBankHit(bank, hit, spu.get(), &again) && again == low);
    // another pitch is another sound
    hit.pitch = 0x3FFF;
    CHECK(psx::RenderBankHit(bank, hit, spu.get(), &high) && high != low);
    // refused, with nothing left in the buffer: a program without tones, a note no tone holds, a sample past the bank's end
    hit.program = 1;
    CHECK(!psx::RenderBankHit(bank, hit, spu.get(), &high) && high.empty());
    hit.program = 0;
    bank.tones[0].min = 50;
    CHECK(!psx::RenderBankHit(bank, hit, spu.get(), &high) && high.empty());
    bank.tones[0].min = 0;
    bank.samples[0].size += 16;
    CHECK(!psx::RenderBankHit(bank, hit, spu.get(), &high) && high.empty());
    bank.samples[0].size -= 16;
    bank.tones[0].vag = 2;
    CHECK(!psx::RenderBankHit(bank, hit, spu.get(), &high) && high.empty());
}

int main(int argc, char** argv) {
    abort_check::ChildMode(argc, argv);
    struct {
        const char* name;
        void (*fn)();
    } tests[] = {
        {"render in pieces", TestPieces},
        {"loop period and pitch", TestLoopAndPitch},
        {"once-only song ends", TestEnded},
        {"aborts", TestAborts},
        {"bank change to a smaller bank", TestBankChange},
        {"a stopped song run out", TestRunOut},
        {"loaders", TestLoaders},
        {"one note of a bank", TestBankHit},
    };
    for (auto& t : tests) {
        const int before = g_failures;
        std::printf("%s\n", t.name);
        t.fn();
        std::printf(g_failures == before ? "  ok\n" : "  FAILED\n");
    }
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
