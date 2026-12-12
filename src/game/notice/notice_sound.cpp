// game/notice/notice_sound.h: the bank read from the cache, the hit rendered once, the mixer asked to play it.
#include "game/notice/notice_sound.h"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "audio/bank_hit.h"
#include "audio/song.h"
#include "audio/sound_sdl.h"
#include "audio/spu.h"
#include "common/cache_manifest.h"
#include "hook/log.h"
#include "os/env.h"
#include "os/file.h"

namespace bof3 {

namespace {

// The recipe (the owner's choice by ear, 2026-12-12): the drum that opens
// song 017, which is program 7's tone for note 42 in that song's bank, at
// the most the SPU plays a sample, four times its own rate (the song plays
// it at about a third). Always the PlayStation's bank, whatever music plays.
constexpr char kBank[] = "BGM013";
constexpr psx::BankHit kHit = {
    7,        // program
    42,       // note
    0x3FFF,   // pitch
    0x2800,   // volume: the level of the renders the owner chose from
    22050,    // held half a second: the hit is over long before
    88200,    // at most two seconds with the echo
};

bool g_tried = false;
std::vector<std::int16_t>& Samples() {
    static std::vector<std::int16_t> samples;   // function-local: see notice.cpp's Queue()
    return samples;
}

// Why there is no sound, once.
void None(const char* why) { Log("notice      no sound for a card: %s", why); }

void Make() {
    char root[os::kMaxPath];
    const std::uint32_t n = os::GetEnv("BOF3X_CACHE", root, sizeof root);
    if (n == 0) return None("no cache (BOF3X_CACHE unset), so no PlayStation sound bank");
    if (n >= sizeof root) return None("BOF3X_CACHE is too long");
    std::size_t len = n;
    while (len > 1 && (root[len - 1] == '\\' || root[len - 1] == '/')) root[--len] = 0;
    // base\bgm is the PSP's in a cache with a PSP base: its banks bear the same names and are not the ones wanted.
    if (bof3x::ManifestPspBase(bof3x::ManifestRead(std::wstring(root, root + len))))
        return None("the cache's base is the PSP's, so it holds no PlayStation sound bank");
    const std::string path = std::string(root, len) + "\\base\\bgm\\bank\\" + kBank + ".DAT";
    if (path.size() >= os::kMaxPath || !os::IsFile(path.c_str())) return None("the cache has no base\\bgm\\bank\\BGM013.DAT");

    std::ifstream file(os::Path(path.c_str()), std::ios::binary);
    std::vector<std::uint8_t> bytes;
    if (file) {
        file.seekg(0, std::ios::end);
        const std::int64_t size = static_cast<std::int64_t>(file.tellg());
        constexpr std::int64_t kMost = std::int64_t{8} << 20;   // far above a bank: its samples fit 0x6B6C0 bytes
        if (size > 0 && size <= kMost) {
            bytes.resize(static_cast<std::size_t>(size));
            file.seekg(0);
            file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size));
            if (static_cast<std::size_t>(file.gcount()) != bytes.size()) bytes.clear();
        }
    }
    if (bytes.empty()) return None("the bank's file could not be read");

    // A file that is not a bank ends the game in psx::LoadBank, naming what is wrong (song.h MusicFatal).
    const auto bank = std::make_unique<psx::Bank>();
    psx::LoadBank(bytes.data(), bytes.size(), bank.get());
    const auto spu = std::make_unique<psx::Spu>();   // 512 KiB: not on the stack, and gone after the render
    if (!psx::RenderBankHit(*bank, kHit, spu.get(), &Samples())) return None("the bank has no tone for the recipe's program and note");
    Log("notice      the cards' sound is made: bank %s, program %d, note %d, pitch %04X, %u samples (DIV-0257)", kBank, kHit.program,
        kHit.note, static_cast<unsigned>(kHit.pitch), static_cast<unsigned>(Samples().size() / 2));
}

}  // namespace

void NoticeSound_Play() {
    if (!g_tried) {
        g_tried = true;
        Make();
    }
    const std::vector<std::int16_t>& samples = Samples();
    if (samples.empty()) return;
    static bool said_played = false, said_not = false;
    const bool played = SoundSdl_PlayOnce(samples.data(), static_cast<unsigned>(samples.size() / 2));
    bool& said = played ? said_played : said_not;
    if (said) return;
    said = true;
    Log(played ? "notice      the cards' sound is played for the first time"
               : "notice      the cards' sound is not played: the SDL sound output is not open");
}

}  // namespace bof3
