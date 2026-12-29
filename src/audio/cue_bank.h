// The sound effects of a DAT container, for a player outside the game (the
// launcher's Jukebox, docs/music-player.md section 7): the container's kind-2
// chunks read as Snd_LoadBank 0x587CD0 reads them (docs/sound-import.md
// section 1), and one cue played as Sound_PlayEffect 0x587740 plays it - up
// to four voices at once, each at its own rate, at full level and centred -
// through the mixer's rule (sound_sdl.cpp Feed: linear interpolation between
// source frames, the sum clipped to 16 bits).
//
// Portable and standalone: no Windows, no game addresses, and no game data:
// the container is the player's.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace cue_bank {

struct Voice {
    std::vector<std::int16_t> pcm;   // mono
    std::uint32_t rate = 0;          // Hz: the cue word's, not the WAV header's
    bool loop = false;
    bool operator==(const Voice& o) const { return rate == o.rate && loop == o.loop && pcm == o.pcm; }
};

struct Cue {
    unsigned id = 0;   // bank << 8 | cue, the number Sound_PlayEffect takes
    std::vector<Voice> voices;
    bool Loops() const {
        for (const Voice& v : voices)
            if (v.loop) return true;
        return false;
    }
    bool SameSound(const Cue& o) const { return voices == o.voices; }
};

inline constexpr unsigned kCues = 24, kVoicesPerCue = 4, kEntries = 64;
inline constexpr std::size_t kVoiceTable = 0x180, kBankHead = 0x380, kChunkHead = 16;
inline constexpr std::uint32_t kRateMin = 100;   // the mixer's least (sound_sdl.cpp kFrequencyMin)

inline std::uint32_t Le32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) | static_cast<std::uint32_t>(p[1]) << 8 |
           static_cast<std::uint32_t>(p[2]) << 16 | static_cast<std::uint32_t>(p[3]) << 24;
}

// A WAV of the port's: RIFF, a 16-byte PCM fmt chunk, mono, 16-bit, then its
// data. Every bank entry and every numbered SND\ file has this form (measured
// 2026-12-15). False, with `why`, for any other.
inline bool ReadWave(const std::uint8_t* p, std::size_t size, std::vector<std::int16_t>* pcm, std::uint32_t* rate,
                     std::string* why) {
    if (size < 44 || std::memcmp(p, "RIFF", 4) != 0 || std::memcmp(p + 8, "WAVEfmt ", 8) != 0 || Le32(p + 16) != 16 ||
        std::memcmp(p + 36, "data", 4) != 0) {
        *why = "not a WAV in the game's form";
        return false;
    }
    if (p[20] != 1 || p[21] != 0 || p[22] != 1 || p[23] != 0 || p[34] != 16 || p[35] != 0) {
        *why = "a WAV that is not 16-bit mono PCM";
        return false;
    }
    const std::size_t bytes = Le32(p + 40);
    if (bytes > size - 44 || bytes < 2) {
        *why = "a WAV whose samples run past its end";
        return false;
    }
    *rate = Le32(p + 24);
    pcm->resize(bytes / 2);
    std::memcpy(pcm->data(), p + 44, pcm->size() * sizeof(std::int16_t));
    return true;
}

// Appends every cue of the container's banks that plays a sample, in file
// order; a cue of stop words alone is silent and is left out. False, with
// `why`, when the container or a bank is malformed.
inline bool ReadContainer(const std::uint8_t* file, std::size_t size, std::vector<Cue>* out, std::string* why) {
    std::size_t at = 0;
    while (at + kChunkHead <= size) {
        const std::uint8_t kind = file[at];
        const std::uint32_t tag = Le32(file + at + 4);
        const std::size_t bytes = Le32(file + at + 8);
        if (bytes > size - at - kChunkHead) {
            *why = "a chunk runs past the end of the file";
            return false;
        }
        const std::uint8_t* const bank = file + at + kChunkHead;
        at += kChunkHead + bytes;
        if (kind != 2) continue;
        if (bytes < kBankHead || tag == 0 || tag > 0xFF) {
            *why = "a sound bank that is too short or has no bank number";
            return false;
        }
        for (unsigned c = 0; c < kCues; ++c) {
            Cue cue;
            cue.id = tag << 8 | c;
            for (unsigned w = 0; w < kVoicesPerCue; ++w) {
                const std::uint32_t word = Le32(bank + 16 * c + 4 * w);
                const unsigned entry = word & 0xFF;
                if (word == 0 || entry == 0xFF) continue;   // no voice; a stop
                if (entry >= kEntries) {
                    *why = "a sound that names a sample past the bank's table";
                    return false;
                }
                const std::size_t from = Le32(bank + kVoiceTable + 8 * entry);
                const std::size_t length = Le32(bank + kVoiceTable + 8 * entry + 4);
                if (from > bytes || length > bytes - from) {
                    *why = "a sample that runs past its bank";
                    return false;
                }
                Voice v;
                std::uint32_t own = 0;
                if (!ReadWave(bank + from, length, &v.pcm, &own, why)) return false;
                v.rate = word >> 16 ? word >> 16 : own;   // 0: the format's, as SetFrequency takes it
                v.loop = (word & 0x8000) != 0;
                if (v.rate < kRateMin) {
                    *why = "a sound with a playback rate that is too low";
                    return false;
                }
                cue.voices.push_back(std::move(v));
            }
            if (!cue.voices.empty()) out->push_back(std::move(cue));
        }
    }
    return true;
}

// The voices mixed to 44,100 Hz stereo.
class Mixer {
public:
    explicit Mixer(std::vector<Voice> voices) : voices_(std::move(voices)), at_(voices_.size(), 0), step_(voices_.size()) {
        for (std::size_t n = 0; n < voices_.size(); ++n)
            step_[n] = (static_cast<std::uint64_t>(voices_[n].rate) << 32) / 44100u;
    }

    void Render(std::int16_t* out, int frames) {
        for (int i = 0; i < frames; ++i, out += 2) {
            double sum = 0;
            for (std::size_t n = 0; n < voices_.size(); ++n) {
                const Voice& v = voices_[n];
                const std::uint64_t length = v.pcm.size();
                if (length == 0) continue;
                std::uint64_t& at = at_[n];
                if (at >> 32 >= length) {
                    if (!v.loop) continue;
                    at %= length << 32;
                }
                const std::uint64_t k = at >> 32;
                // the last frame leans on itself, or on the first when it loops
                const std::uint64_t next = k + 1 < length ? k + 1 : v.loop ? 0 : k;
                const double part = static_cast<double>(at & 0xFFFFFFFFu) / 4294967296.0;
                sum += v.pcm[static_cast<std::size_t>(k)] * (1.0 - part) + v.pcm[static_cast<std::size_t>(next)] * part;
                at += step_[n];
            }
            const double held = sum > 32767 ? 32767 : sum < -32768 ? -32768 : sum;
            out[0] = out[1] = static_cast<std::int16_t>(held);
        }
    }

    // No voice has a sample left.
    bool Ended() const {
        for (std::size_t n = 0; n < voices_.size(); ++n)
            if (!voices_[n].pcm.empty() && (voices_[n].loop || at_[n] >> 32 < voices_[n].pcm.size())) return false;
        return true;
    }

private:
    std::vector<Voice> voices_;
    std::vector<std::uint64_t> at_;     // 32.32 source frames
    std::vector<std::uint64_t> step_;   // 32.32 source frames per output frame
};

}  // namespace cue_bank
