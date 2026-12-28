// One note of a sound bank through the SPU model alone, to a buffer: the
// sample a program plays for a note, at a pitch the caller gives, with the
// tone's own envelope and the game's reverb. No sequencer and no song: what
// the notices' sound is made from (docs/achievements-round.md D-5).
//
// Portable and standalone: no Windows, no game addresses. The bank is the
// player's; nothing of it is in this file.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "audio/song.h"
#include "audio/spu.h"

namespace psx {

struct BankHit {
    int program = 0;             // the bank's program
    int note = 0;                // the note that picks the program's tone (its range holds the note)
    std::uint16_t pitch = 0;     // the SPU's PITCH: 0x1000 is the sample's own rate, 0x3FFF the most
    std::uint16_t volume = 0;    // VOLL and VOLR, fixed mode (0..0x3FFF)
    int held_frames = 0;         // samples from the key on to the key off
    int max_frames = 0;          // the longest buffer made
};

// The SPU address the sample is put at: the music bank's own (seq.h kBankAddress).
inline constexpr std::uint32_t kBankHitAddress = 0x1010;
// The game's reverb: SsUtSetReverbType(1) is the Room preset, and
// SsUtSetReverbDepth(40, 40) makes EVOL 40 * 0x7FFF / 127 (seq.cpp Reset).
inline constexpr char kBankHitReverb[] = "Room";
inline constexpr std::uint16_t kBankHitReverbDepth = 40 * 0x7FFF / 127;
// The buffer ends where this many samples in a row are all within kBankHitQuiet of zero.
inline constexpr int kBankHitQuietRun = 2205;   // 50 ms
inline constexpr int kBankHitQuiet = 8;

// False, with `stereo` empty, when the bank has no such tone or its sample is
// not whole in the bank. Else `stereo` holds interleaved left and right at
// 44,100 Hz, from the key on to the end of the echo (or max_frames). `spu` is
// reset and left as the render ends; it is the caller's because it is 512 KiB.
inline bool RenderBankHit(const Bank& bank, const BankHit& hit, Spu* spu, std::vector<std::int16_t>* stereo) {
    stereo->clear();
    if (hit.program < 0 || hit.program > 127 || hit.max_frames <= 0 || hit.held_frames < 0) return false;
    const BankProgram& program = bank.programs[hit.program];
    if (program.block == 0xFF) return false;
    const BankTone* tone = nullptr;
    for (unsigned t = 0; t < program.tones && t < 16; ++t) {
        const std::size_t index = static_cast<std::size_t>(program.block) * 16 + t;
        if (index >= bank.tones.size()) return false;
        const BankTone& candidate = bank.tones[index];
        if (candidate.min <= hit.note && hit.note <= candidate.max) {
            tone = &candidate;
            break;
        }
    }
    if (!tone || tone->vag == 0 || tone->vag > bank.samples.size()) return false;
    const BankSample& sample = bank.samples[tone->vag - 1u];
    if (sample.size == 0 || sample.size % 16 != 0 || sample.offset > bank.body.size() || sample.size > bank.body.size() - sample.offset)
        return false;
    if (sample.size > Spu::kRamBytes / 2) return false;   // far from the reverb's work area at the top

    const SpuReverbPreset* room = nullptr;
    for (int i = 0; i < kSpuReverbPresetCount; ++i)
        if (std::strcmp(kSpuReverbPresets[i].name, kBankHitReverb) == 0) room = &kSpuReverbPresets[i];
    if (!room) return false;

    spu->Reset();
    spu->WriteRam(kBankHitAddress, bank.body.data() + sample.offset, sample.size);
    spu->ApplyReverbPreset(*room);
    spu->SetControl(0xC080);   // enabled, unmuted, the reverb on
    spu->SetReverbOutputVolume(kBankHitReverbDepth, kBankHitReverbDepth);
    spu->SetReverbMode(1);     // voice 0 into the reverb
    spu->SetMainVolumeLeft(0x3FFF);
    spu->SetMainVolumeRight(0x3FFF);
    spu->SetVoiceVolumeLeft(0, hit.volume);
    spu->SetVoiceVolumeRight(0, hit.volume);
    spu->SetVoicePitch(0, hit.pitch);
    spu->SetVoiceStartAddress(0, static_cast<std::uint16_t>(kBankHitAddress / 8));
    spu->SetVoiceAdsr1(0, tone->adsr1);
    spu->SetVoiceAdsr2(0, tone->adsr2);
    spu->KeyOn(1);

    constexpr int kPiece = 441;
    std::int16_t piece[2 * kPiece];
    int frames = 0, quiet = 0;
    bool keyed_off = false;
    stereo->reserve(static_cast<std::size_t>(hit.max_frames) * 2);
    while (frames < hit.max_frames) {
        if (!keyed_off && frames >= hit.held_frames) {
            spu->KeyOff(1);
            keyed_off = true;
        }
        int n = hit.max_frames - frames < kPiece ? hit.max_frames - frames : kPiece;
        if (!keyed_off && hit.held_frames - frames < n) n = hit.held_frames - frames;
        spu->Render(piece, n);
        for (int i = 0; i < n; ++i) {
            const bool silent = std::abs(piece[2 * i]) <= kBankHitQuiet && std::abs(piece[2 * i + 1]) <= kBankHitQuiet;
            quiet = silent ? quiet + 1 : 0;
        }
        stereo->insert(stereo->end(), piece, piece + 2 * n);
        frames += n;
        // The voice is off (its envelope released to zero, or the sample ended) and the echo has run out.
        if (frames > Spu::kKeyOnLatency && spu->VoiceAdsrPhase(0) == 4 && quiet >= kBankHitQuietRun) break;
    }
    // The quiet run at the end is not kept.
    const int keep = frames - (quiet < frames ? quiet : frames);
    stereo->resize(static_cast<std::size_t>(keep) * 2);
    return keep > 0;
}

}  // namespace psx
