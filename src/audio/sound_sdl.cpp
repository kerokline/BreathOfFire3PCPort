// DIV-0201: the sound output through SDL3 (sound_sdl.h; docs/x64-build-design.md
// section 6.3, docs/x64-build-round.md stage B group B5).
//
// What the game keeps a pointer to (design 6.2): a DirectSound device in
// Snd_Device, the primary buffer in Snd_Primary, the music ring in
// Music_Buffer with its notify object in Music_Notify, the SND stream in
// SndStream_Buffer, and a static secondary buffer per voice of every loaded
// bank (Sound_Banks' entries, Sound_Channels). It calls them through their
// vtables - 21 methods of three interfaces, sound_callees.h's offsets - and
// through DirectSoundCreate's import slot 0x5C4014. Every one of those words
// is a 32-bit slot of the image, so on the 64-bit host the objects must lie
// below 4 GB and answer through 32-bit out-places: Windows' own dsound.dll
// cannot (x64 descriptors, 8-byte out-pointers), and the owner's call 4 of
// 2026-11-01 retires it for SDL3 rather than a marshalling shim.
//
// The objects here:
//   - Device: a static singleton of ours, IDirectSound's 11 slots. Create
//     writes its address into the slot the game passes (a 32-bit word) and
//     opens one SDL3 device stream, 44,100 Hz 16-bit stereo. CreateSoundBuffer
//     reads the game's 32-bit DSBUFFERDESC (0x24 bytes, the format a 32-bit
//     place at +0x10) and hands out a Buffer.
//   - Buffer: IDirectSoundBuffer's 21 slots, from a static pool (so below 4
//     GB without a heap check), a PCM ring in a heap block, the format, a play
//     cursor in 32.32 fixed-point source frames, frequency, volume and pan in
//     DirectSound's hundredths of a decibel, playing and looping, and up to
//     eight position notifications. The primary is a Buffer with SetFormat and
//     no data: the game sets 22,050 Hz 8-bit stereo on it and writes nothing.
//   - the notify facet: a second vtable pointer inside the Buffer, reached by
//     QueryInterface(IID_IDirectSoundNotify); its Release is the buffer's.
//
// The mixer (Feed, SDL's callback on its device thread): for every frame the
// device asks for, each playing buffer is read at its own rate (linear
// interpolation between source frames, as the WAV dump models DirectSound),
// its volume and pan applied as gains (10^(hundredths / 2000); -10,000 is
// silence), summed and clipped to 16 bits; the play cursor advances by what
// was consumed, so GetCurrentPosition is exact, and a notification fires as
// the cursor moves onto or past its offset - at Play for an offset equal to
// the start position (the ring's offset-0 event, which Music_Pump relies on
// to fill the second half before the cursor reaches it), and on every wrap of
// a looping buffer. A once-only buffer that reaches its end stops with its
// cursor at 0. Stop leaves the cursor where it is, as DirectSound does.
//
// What the game sees of it: the same answers DirectSound gave at the same
// frames up to the device's timing (design 6.4): PLAYING from Play until Stop
// or a once-only end, a cursor advancing at the buffer's rate, GetFrequency
// the effective rate, GetVolume / GetPan what was set, never BUFFERLOST (so
// Restore is a no-op and the lost-buffer paths of SndBuf_Write, SndBuf_Play and
// SndStream_Play are dead). No word of .data is written by this file: only the
// out-places the game passes, which DirectSound wrote too, and the import slot
// in .rdata, outside the state hash's range.
//
// Width: the game's out-slot for an object (Create's `out`, CreateSoundBuffer's,
// QueryInterface's) is a 32-bit word of the image or a local the game zeroed,
// so the object's address is written as 4 bytes in both widths - an 8-byte
// write at &Snd_Primary would clobber Music_Buffer beside it. Lock's out-pointers
// are the game's own locals (void* first / second in SndBuf_Write), native in
// width, and get a whole pointer. Everything else the game passes is a 32-bit
// value (unsigned long is 32 bits on Win64 too) or a native pointer to a local.
// Nothing in this file is conditional on the width. On Linux `long` is 8 bytes:
// so the game's LONGs (volume, pan, the notify offset), which it passes and
// points at as 32-bit words, are std::int32_t / std::uint32_t here, not `long` -
// a `long*` wrote 8 bytes into its 4-byte local, a `long` parameter read a
// negative level zero-extended (-600 as 4,294,966,696, refused). The HRESULT
// results stay `long`: the caller reads the low 32 bits of the register.
#include "audio/sound_sdl.h"

#include <SDL3/SDL.h>

#include <cmath>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "bof3/symbols.gen.h"
#include "common/image_base.h"
#include "common/simd.h"
#include "hook/detour.h"
#include "hook/host.h"
#include "hook/log.h"
#include "os/env.h"
#include "os/event.h"
#include "os/memory.h"

#if BOF3_SIMD_X86
#include <immintrin.h>
#elif BOF3_SIMD_ARM64
#include <arm_neon.h>
#endif

namespace bof3 {
namespace {

constexpr unsigned kOutRate = 44100;     // the device stream's rate: the music ring's own
constexpr unsigned kOutChannels = 2;
constexpr unsigned kChunk = 1024;        // output frames a render pass
constexpr unsigned kPool = 1024;         // buffers at once: six banks of 64 voices, the ring, the stream, the primary
constexpr unsigned kMaxNotify = 8;       // the ring asks for two
constexpr unsigned kWriteLeadMs = 15;    // DirectSound's write cursor runs about this far ahead of the play cursor

// HRESULTs, dsound.h's.
constexpr long kOk = 0;
constexpr long kNoInterface = static_cast<long>(0x80004002u);          // E_NOINTERFACE
constexpr long kNoAggregation = static_cast<long>(0x80040110u);        // CLASS_E_NOAGGREGATION
constexpr long kInvalidParam = static_cast<long>(0x80070057u);         // DSERR_INVALIDPARAM
constexpr long kInvalidCall = static_cast<long>(0x88780032u);          // DSERR_INVALIDCALL
constexpr long kNoDriver = static_cast<long>(0x88780078u);             // DSERR_NODRIVER
constexpr long kAlreadyInitialized = static_cast<long>(0x88780082u);   // DSERR_ALREADYINITIALIZED
// DSBCAPS_*, DSBPLAY_*, DSBSTATUS_*, DSBLOCK_*.
constexpr std::uint32_t kCapsPrimary = 0x1;   // DSBCAPS_PRIMARYBUFFER; the rest of the flags are recorded, not read
constexpr std::uint32_t kPlayLooping = 0x1;
constexpr std::uint32_t kStatusPlaying = 0x1, kStatusLooping = 0x4;
constexpr std::uint32_t kLockFromWriteCursor = 0x1, kLockEntireBuffer = 0x2;
constexpr std::int32_t kVolumeMin = -10000, kVolumeMax = 0, kPanLeft = -10000, kPanRight = 10000;
constexpr std::uint32_t kFrequencyMin = 100, kFrequencyMax = 200000;
constexpr std::uint32_t kDescSize = 0x24, kFormatSize = 0x12;
// IID_IDirectSoundNotify {B0210783-89CD-11D0-AF08-00A0C925CD16}, the bytes of
// the game's own copy at 0x5C45B8 (sound_callees.h kIidNotify).
constexpr unsigned char kIidNotify[16] = {0x83, 0x07, 0x21, 0xB0, 0xCD, 0x89, 0xD0, 0x11,
                                          0xAF, 0x08, 0x00, 0xA0, 0xC9, 0x25, 0xCD, 0x16};
// IID_IUnknown and IID_IDirectSoundBuffer, answered with the buffer itself.
constexpr unsigned char kIidUnknown[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0x46};
constexpr unsigned char kIidBuffer[16] = {0x85, 0xFA, 0x9A, 0x27, 0x81, 0x49, 0xCE, 0x11,
                                          0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60};   // {279AFA85-4981-11CE-A521-0020AF0BE560}
// The game's own copy of IID_IDirectSoundNotify, .rdata 0x5C45B8 (sound_callees.h kIidNotify): the
// self-test reads it against kIidNotify above.
constexpr std::uint32_t kIidNotifyVa = 0x5C45B8;

// --- Width helpers ----------------------------------------------------------

template <class T>
T* Widen(std::uint32_t place) { return Wide(T*, place); }

std::uint32_t U32At(const void* p, unsigned off) {
    std::uint32_t v;
    std::memcpy(&v, static_cast<const unsigned char*>(p) + off, 4);
    return v;
}
std::uint16_t U16At(const void* p, unsigned off) {
    std::uint16_t v;
    std::memcpy(&v, static_cast<const unsigned char*>(p) + off, 2);
    return v;
}

// An object's address into the game's out-slot, as 4 bytes (the header
// comment's width rule).
void PutObject(void** out, const void* object) {
    const std::uint32_t word = Low32(object);
    std::memcpy(out, &word, 4);
}

// --- The lock ----------------------------------------------------------------

// Recursive, as the critical section it replaced was: Lock holds it and asks
// GetCurrentPosition, which takes it again.
std::recursive_mutex g_lock;
struct Guard {
    Guard() { g_lock.lock(); }
    ~Guard() { g_lock.unlock(); }
};

// --- The objects --------------------------------------------------------------

struct Format {
    std::uint16_t tag = 0, channels = 0, block = 0, bits = 0, cb = 0;
    std::uint32_t rate = 0, avg = 0;
};

Format ReadFormat(const void* p) {
    Format f;
    f.tag = U16At(p, 0x00);
    f.channels = U16At(p, 0x02);
    f.rate = U32At(p, 0x04);
    f.avg = U32At(p, 0x08);
    f.block = U16At(p, 0x0C);
    f.bits = U16At(p, 0x0E);
    f.cb = U16At(p, 0x10);
    return f;
}

void WriteFormat(const Format& f, void* p) {
    unsigned char b[kFormatSize];
    std::memcpy(b + 0x00, &f.tag, 2);
    std::memcpy(b + 0x02, &f.channels, 2);
    std::memcpy(b + 0x04, &f.rate, 4);
    std::memcpy(b + 0x08, &f.avg, 4);
    std::memcpy(b + 0x0C, &f.block, 2);
    std::memcpy(b + 0x0E, &f.bits, 2);
    std::memcpy(b + 0x10, &f.cb, 2);
    std::memcpy(p, b, kFormatSize);
}

struct Notification {
    std::uint32_t offset;
    os::Event event;   // the game's, made through its CreateEventA import
};

// BOF3X_MUSIC_META (MusicMeta) telemetry kept outside Buffer and outside the
// 4 GB based-image window, allocated on demand ONLY when MusicMeta() is true.
struct BufferMeta {
  unsigned head_n = 0;  // output frames of the Play's first kMetaHead counted
  std::int32_t head_peak = 0;
  double head_sq = 0.0;
  float jump = 0.0f;                // the largest change of gain from one output frame to the next, of full scale
  std::uint32_t frames_played = 0;  // output frames mixed since Play
  std::int16_t last[441] = {};      // the last 10 ms given, as magnitudes
  unsigned last_at = 0;
};

struct Buffer {
    void* vtable;          // +0: IDirectSoundBuffer's
    void* notify_vtable;   // the IDirectSoundNotify facet: its address is what QueryInterface hands out
    unsigned refs;         // the buffer's and the facet's together
    bool live, primary, playing, looping;
    Format format;
    std::uint32_t flags;   // the descriptor's
    std::uint32_t size;    // bytes
    unsigned char* data;   // the ring; null for the primary
    std::uint64_t pos;     // the play cursor, 32.32 fixed-point source frames
    std::uint64_t step;    // source frames an output frame advances, 32.32
    std::uint32_t frequency;   // 0: the format's rate
    std::int32_t volume, pan;   // LONGs: 32 bits in both widths, and on Linux, where `long` is 8 bytes
    float gain_l, gain_r;   // what the level and pan ask for
    float mix_l, mix_r;     // what the mix applies: the same, but for `slew`
    float slew_step_l, slew_step_r;  // precomputed per-frame linear slew delta (avoids per-sample float div)
    unsigned slew;          // SoundSdl_SlewVolume: output frames a change made while playing takes (0: none)
    unsigned slew_left;
    unsigned since_play;    // output frames mixed since Play, up to `slew`: a level set sooner is the sound's first, taken at once
    unsigned notify_count;
    Notification notifies[kMaxNotify];
    bool fresh;            // played and not yet mixed: the music log's "first mixed" line (MusicLog)
};
static_assert(sizeof(Buffer) <= 320, "MusicMeta telemetry must stay out of the 4 GB window Buffer pool");

struct Device {
    void* vtable;
    unsigned refs;
    bool cooperative;
    std::uint32_t level;
};

void* g_device_vtable[0x2C / 4];
void* g_buffer_vtable[0x54 / 4];
void* g_notify_vtable[0x10 / 4];
// The game holds the device and each buffer in a word (Snd_Device, a voice
// entry, ...: PutObject), so in the based build both lie in the room of ours
// (docs/based-image-design.md 5.2).
BOF3_IN_WINDOW(Device, g_device, {g_device_vtable, 0, false, 0});
BOF3_IN_WINDOW(Buffer[kPool], g_pool);
static_assert(kPool % 64 == 0, "kPool must be a multiple of 64 for g_playing_mask");
std::uint64_t g_playing_mask[kPool / 64] = {};  // 128-byte active secondary buffer bitmask
BufferMeta* g_meta[kPool] = {};                 // side table allocated only when MusicMeta() is true
unsigned g_live = 0, g_live_max = 0, g_made = 0;
SDL_AudioStream* g_stream = nullptr;
bool g_audio_up = false;   // SDL_InitSubSystem(AUDIO) succeeded
bool g_on = false;         // the slot bound to Create
bool g_patched = false;    // the PatchBytes made (its OFF answer logged); the self-test skips it
std::uint64_t g_frames_out = 0;   // frames the device took

// A sound of ours beside the game's buffers (SoundSdl_PlayOnce): the caller's
// 44,100 Hz stereo samples, mixed once from `g_once_at`; null when none plays.
const std::int16_t* g_once = nullptr;
unsigned g_once_frames = 0, g_once_at = 0;

// BOF3X_MUSIC_LOG=1 (sound.cpp's switch, read here apart): a line at each
// secondary buffer's Play and at its first mix after it, with the device's
// frame count - where a sound starts as the device hears it, against where
// the game asked (known-defects.md D406). Off by default; no behaviour.
bool MusicLog() {
    static const bool on = [] {
        const char* v = std::getenv("BOF3X_MUSIC_LOG");
        return v && v[0] && v[0] != '0';
    }();
    return on;
}

// BOF3X_MUSIC_META=1 (tooling): a `music_meta` line for each Play and Stop
// of a slewed buffer (the music's): its level, and what it gave the mix in
// its first 50 ms and last 10 ms. Numbers of the sound, not the sound: what
// two builds' runs are compared by (tools/music_meta.py).
bool MusicMeta() {
    static const bool on = [] {
        const char* v = std::getenv("BOF3X_MUSIC_META");
        return v && v[0] && v[0] != '0';
    }();
    return on;
}
constexpr unsigned kMetaHead = 2205;   // output frames: 50 ms
double MetaDb(double amplitude) { return amplitude < 1.0 ? -99.0 : 20.0 * std::log10(amplitude / 32768.0); }

Buffer* Self(void* p) { return static_cast<Buffer*>(p); }
Buffer* OfNotify(void* p) {
    return reinterpret_cast<Buffer*>(static_cast<unsigned char*>(p) - offsetof(Buffer, notify_vtable));
}
inline unsigned PoolIndex(const Buffer* b) noexcept {
  return static_cast<unsigned>(b - g_pool);
}
inline void MarkPlaying(const Buffer* b) noexcept {
  const unsigned idx = PoolIndex(b);
  g_playing_mask[idx >> 6] |= (std::uint64_t{1} << (idx & 63));
}
inline void ClearPlaying(const Buffer* b) noexcept {
  const unsigned idx = PoolIndex(b);
  g_playing_mask[idx >> 6] &= ~(std::uint64_t{1} << (idx & 63));
}
BufferMeta* EnsureMeta(const Buffer* b) {
  const unsigned idx = PoolIndex(b);
  if (!g_meta[idx]) g_meta[idx] = new BufferMeta{};
  return g_meta[idx];
}

// --- SIMD mixer kernels (Scalar / SSE2 / AVX2 / NEON) -------------------------

enum MixIsa : int {
  kMixScalar = 0,
  kMixSse2 = 1,
  kMixAvx2 = 2,
  kMixNeon = 3,
};

inline int ResolveMixIsa() noexcept {
  const simd::Isa isa = simd::ActiveIsa();
#if BOF3_SIMD_ARM64
  return isa == simd::Isa::Neon ? kMixNeon : kMixScalar;
#elif BOF3_SIMD_X86
  if (isa == simd::Isa::Avx2) return kMixAvx2;
  if (isa >= simd::Isa::Sse2 && isa != simd::Isa::Neon) return kMixSse2;
  return kMixScalar;
#else
  (void)isa;
  return kMixScalar;
#endif
}

inline void AccumS16Scalar(std::int32_t* acc, const std::int16_t* src, unsigned count) noexcept {
  const std::int16_t* const end = src + count;
  while (src < end) *acc++ += *src++;
}

inline void AccumStereoGainScalar(std::int32_t* acc, const std::int16_t* src, unsigned frames, float mix_l,
                                  float mix_r) noexcept {
  for (unsigned i = 0; i < frames; ++i) {
    acc[2 * i] += static_cast<std::int32_t>(std::lrint(src[2 * i] * mix_l));
    acc[2 * i + 1] += static_cast<std::int32_t>(std::lrint(src[2 * i + 1] * mix_r));
  }
}

inline void PackS32ToS16Scalar(std::int16_t* out, const std::int32_t* acc, unsigned count) noexcept {
  for (unsigned i = 0; i < count; ++i) {
    const std::int32_t v = acc[i];
    out[i] = static_cast<std::int16_t>(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
  }
}

#if BOF3_SIMD_X86
BOF3_SIMD_TARGET("sse2")
void AccumS16Sse2(std::int32_t* acc, const std::int16_t* src, unsigned count) noexcept {
  const __m128i zero = _mm_setzero_si128();
  unsigned i = 0;
  for (; i + 8 <= count; i += 8) {
    const __m128i s = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + i));
    const __m128i sign = _mm_cmpgt_epi16(zero, s);
    const __m128i lo = _mm_unpacklo_epi16(s, sign);
    const __m128i hi = _mm_unpackhi_epi16(s, sign);
    const __m128i a0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(acc + i));
    const __m128i a1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(acc + i + 4));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(acc + i), _mm_add_epi32(a0, lo));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(acc + i + 4), _mm_add_epi32(a1, hi));
  }
  if (i < count) AccumS16Scalar(acc + i, src + i, count - i);
}

BOF3_SIMD_TARGET("avx2")
void AccumS16Avx2(std::int32_t* acc, const std::int16_t* src, unsigned count) noexcept {
  unsigned i = 0;
  for (; i + 16 <= count; i += 16) {
    const __m256i v0 = _mm256_cvtepi16_epi32(_mm_loadu_si128(reinterpret_cast<const __m128i*>(src + i)));
    const __m256i v1 = _mm256_cvtepi16_epi32(_mm_loadu_si128(reinterpret_cast<const __m128i*>(src + i + 8)));
    const __m256i a0 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(acc + i));
    const __m256i a1 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(acc + i + 8));
    _mm256_storeu_si256(reinterpret_cast<__m256i*>(acc + i), _mm256_add_epi32(a0, v0));
    _mm256_storeu_si256(reinterpret_cast<__m256i*>(acc + i + 8), _mm256_add_epi32(a1, v1));
  }
  for (; i + 8 <= count; i += 8) {
    const __m256i v0 = _mm256_cvtepi16_epi32(_mm_loadu_si128(reinterpret_cast<const __m128i*>(src + i)));
    const __m256i a0 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(acc + i));
    _mm256_storeu_si256(reinterpret_cast<__m256i*>(acc + i), _mm256_add_epi32(a0, v0));
  }
  if (i < count) AccumS16Scalar(acc + i, src + i, count - i);
}

BOF3_SIMD_TARGET("sse2")
void AccumStereoGainSse2(std::int32_t* acc, const std::int16_t* src, unsigned frames, float mix_l,
                         float mix_r) noexcept {
  const __m128i zero = _mm_setzero_si128();
  const __m128 g = _mm_set_ps(mix_r, mix_l, mix_r, mix_l);
  unsigned f = 0;
  for (; f + 4 <= frames; f += 4) {
    const unsigned k = 2 * f;
    const __m128i s = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + k));
    const __m128i sign = _mm_cmpgt_epi16(zero, s);
    const __m128 f0 = _mm_cvtepi32_ps(_mm_unpacklo_epi16(s, sign));
    const __m128 f1 = _mm_cvtepi32_ps(_mm_unpackhi_epi16(s, sign));
    const __m128i p0 = _mm_cvtps_epi32(_mm_mul_ps(f0, g));
    const __m128i p1 = _mm_cvtps_epi32(_mm_mul_ps(f1, g));
    const __m128i a0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(acc + k));
    const __m128i a1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(acc + k + 4));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(acc + k), _mm_add_epi32(a0, p0));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(acc + k + 4), _mm_add_epi32(a1, p1));
  }
  if (f < frames) AccumStereoGainScalar(acc + 2 * f, src + 2 * f, frames - f, mix_l, mix_r);
}

BOF3_SIMD_TARGET("avx2")
void AccumStereoGainAvx2(std::int32_t* acc, const std::int16_t* src, unsigned frames, float mix_l,
                         float mix_r) noexcept {
  const __m256 g = _mm256_set_ps(mix_r, mix_l, mix_r, mix_l, mix_r, mix_l, mix_r, mix_l);
  unsigned f = 0;
  for (; f + 4 <= frames; f += 4) {
    const unsigned k = 2 * f;
    const __m128i s = _mm_loadu_si128(reinterpret_cast<const __m128i*>(src + k));
    const __m256 fv = _mm256_cvtepi32_ps(_mm256_cvtepi16_epi32(s));
    const __m256i pv = _mm256_cvtps_epi32(_mm256_mul_ps(fv, g));
    const __m256i av = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(acc + k));
    _mm256_storeu_si256(reinterpret_cast<__m256i*>(acc + k), _mm256_add_epi32(av, pv));
  }
  if (f < frames) AccumStereoGainScalar(acc + 2 * f, src + 2 * f, frames - f, mix_l, mix_r);
}

BOF3_SIMD_TARGET("sse2")
void PackS32ToS16Sse2(std::int16_t* out, const std::int32_t* acc, unsigned count) noexcept {
  unsigned i = 0;
  for (; i + 8 <= count; i += 8) {
    const __m128i a0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(acc + i));
    const __m128i a1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(acc + i + 4));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(out + i), _mm_packs_epi32(a0, a1));
  }
  if (i < count) PackS32ToS16Scalar(out + i, acc + i, count - i);
}

BOF3_SIMD_TARGET("avx2")
void PackS32ToS16Avx2(std::int16_t* out, const std::int32_t* acc, unsigned count) noexcept {
  unsigned i = 0;
  for (; i + 16 <= count; i += 16) {
    const __m256i a0 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(acc + i));
    const __m256i a1 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(acc + i + 8));
    const __m256i packed = _mm256_packs_epi32(a0, a1);
    const __m256i ordered = _mm256_permute4x64_epi64(packed, _MM_SHUFFLE(3, 1, 2, 0));
    _mm256_storeu_si256(reinterpret_cast<__m256i*>(out + i), ordered);
  }
  for (; i + 8 <= count; i += 8) {
    const __m128i a0 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(acc + i));
    const __m128i a1 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(acc + i + 4));
    _mm_storeu_si128(reinterpret_cast<__m128i*>(out + i), _mm_packs_epi32(a0, a1));
  }
  if (i < count) PackS32ToS16Scalar(out + i, acc + i, count - i);
}
#endif

#if BOF3_SIMD_ARM64
void AccumS16Neon(std::int32_t* acc, const std::int16_t* src, unsigned count) noexcept {
  unsigned i = 0;
  for (; i + 8 <= count; i += 8) {
    const int16x8_t s = vld1q_s16(src + i);
    vst1q_s32(acc + i, vaddw_s16(vld1q_s32(acc + i), vget_low_s16(s)));
    vst1q_s32(acc + i + 4, vaddw_high_s16(vld1q_s32(acc + i + 4), s));
  }
  if (i < count) AccumS16Scalar(acc + i, src + i, count - i);
}

void AccumStereoGainNeon(std::int32_t* acc, const std::int16_t* src, unsigned frames, float mix_l,
                         float mix_r) noexcept {
  const float32x4_t g = {mix_l, mix_r, mix_l, mix_r};
  unsigned f = 0;
  for (; f + 4 <= frames; f += 4) {
    const unsigned k = 2 * f;
    const int16x8_t s = vld1q_s16(src + k);
    const float32x4_t f0 = vcvtq_f32_s32(vmovl_s16(vget_low_s16(s)));
    const float32x4_t f1 = vcvtq_f32_s32(vmovl_high_s16(s));
    const int32x4_t p0 = vcvtnq_s32_f32(vmulq_f32(f0, g));
    const int32x4_t p1 = vcvtnq_s32_f32(vmulq_f32(f1, g));
    vst1q_s32(acc + k, vaddq_s32(vld1q_s32(acc + k), p0));
    vst1q_s32(acc + k + 4, vaddq_s32(vld1q_s32(acc + k + 4), p1));
  }
  if (f < frames) AccumStereoGainScalar(acc + 2 * f, src + 2 * f, frames - f, mix_l, mix_r);
}

void PackS32ToS16Neon(std::int16_t* out, const std::int32_t* acc, unsigned count) noexcept {
  unsigned i = 0;
  for (; i + 8 <= count; i += 8) {
    const int16x4_t lo = vqmovn_s32(vld1q_s32(acc + i));
    const int16x4_t hi = vqmovn_s32(vld1q_s32(acc + i + 4));
    vst1q_s16(out + i, vcombine_s16(lo, hi));
  }
  if (i < count) PackS32ToS16Scalar(out + i, acc + i, count - i);
}
#endif

void AccumulateS16ToS32(std::int32_t* acc, const std::int16_t* src, unsigned count, int isa_kind) noexcept {
  switch (isa_kind) {
#if BOF3_SIMD_X86
    case kMixAvx2:
      AccumS16Avx2(acc, src, count);
      return;
    case kMixSse2:
      AccumS16Sse2(acc, src, count);
      return;
#elif BOF3_SIMD_ARM64
    case kMixNeon:
      AccumS16Neon(acc, src, count);
      return;
#endif
    default:
      AccumS16Scalar(acc, src, count);
      return;
  }
}

void AccumulateStereoGainS16ToS32(std::int32_t* acc, const std::int16_t* src, unsigned frames, float mix_l, float mix_r,
                                  int isa_kind) noexcept {
  switch (isa_kind) {
#if BOF3_SIMD_X86
    case kMixAvx2:
      AccumStereoGainAvx2(acc, src, frames, mix_l, mix_r);
      return;
    case kMixSse2:
      AccumStereoGainSse2(acc, src, frames, mix_l, mix_r);
      return;
#elif BOF3_SIMD_ARM64
    case kMixNeon:
      AccumStereoGainNeon(acc, src, frames, mix_l, mix_r);
      return;
#endif
    default:
      AccumStereoGainScalar(acc, src, frames, mix_l, mix_r);
      return;
  }
}

void PackS32ToS16(std::int16_t* out, const std::int32_t* acc, unsigned count, int isa_kind) noexcept {
  switch (isa_kind) {
#if BOF3_SIMD_X86
    case kMixAvx2:
      PackS32ToS16Avx2(out, acc, count);
      return;
    case kMixSse2:
      PackS32ToS16Sse2(out, acc, count);
      return;
#elif BOF3_SIMD_ARM64
    case kMixNeon:
      PackS32ToS16Neon(out, acc, count);
      return;
#endif
    default:
      PackS32ToS16Scalar(out, acc, count);
      return;
  }
}

// A method on an object that is not one of ours, or one already released:
// the loud answer, never a read of free memory.
bool InPool(const void* b) {
    const std::uintptr_t at = reinterpret_cast<std::uintptr_t>(b), lo = reinterpret_cast<std::uintptr_t>(g_pool);
    return at >= lo && at < lo + sizeof g_pool && (at - lo) % sizeof(Buffer) == 0;
}
void CheckBuffer(const Buffer* b, const char* method) {
    if (!InPool(b))
        Fatal("sound_sdl: %s on %p, which is no buffer of ours", method, static_cast<const void*>(b));
    if (!b->live) Fatal("sound_sdl: %s on buffer %p after its last Release", method, static_cast<const void*>(b));
}
void CheckDevice(const void* d, const char* method) {
    if (d != &g_device) Fatal("sound_sdl: %s on %p, which is not our device", method, d);
    if (g_device.refs == 0) Fatal("sound_sdl: %s on the device after its last Release", method);
}

std::uint32_t EffectiveRate(const Buffer* b) { return b->frequency ? b->frequency : b->format.rate; }

void SetStep(Buffer* b) {
    const std::uint64_t rate = EffectiveRate(b);
    b->step = (rate << 32) / kOutRate;
}

float Gain(std::int32_t hundredths) {
    if (hundredths <= kVolumeMin) return 0.0f;
    if (hundredths >= 0) return 1.0f;
    return static_cast<float>(std::pow(10.0, hundredths / 2000.0));
}

// MusicMeta: a gain change in one output frame, the largest kept - as a
// part of full scale, since what a step is heard as goes by its size, not
// by its ratio (a step near silence is a large ratio and no sound).
void MetaJump(BufferMeta* m, float from, float to) {
  const float d = from > to ? from - to : to - from;
  if (d > m->jump) m->jump = d;
}

constexpr unsigned kSlewAttack = 220;   // output frames (5 ms): a slewed buffer's rise from nothing at Play

void SetGains(Buffer* b) {
    const float v = Gain(b->volume);
    const float l = b->pan > 0 ? Gain(-b->pan) : 1.0f;
    const float r = b->pan < 0 ? Gain(b->pan) : 1.0f;
    b->gain_l = v * l;
    b->gain_r = v * r;
    if (b->playing && b->slew != 0) {
        // In the Play's first frame the level is the sound's first: reached in
        // 5 ms, like the Play itself (BufPlay), not over a frame.
        b->slew_left = b->since_play >= b->slew ? b->slew : kSlewAttack;
        const float inv = 1.0f / static_cast<float>(b->slew_left);
        b->slew_step_l = (b->gain_l - b->mix_l) * inv;
        b->slew_step_r = (b->gain_r - b->mix_r) * inv;
    } else {
        b->mix_l = b->gain_l;
        b->mix_r = b->gain_r;
        b->slew_left = 0;
        b->slew_step_l = 0.0f;
        b->slew_step_r = 0.0f;
    }
}

std::uint32_t FramesOf(const Buffer* b) { return b->format.block ? b->size / b->format.block : 0; }
std::uint32_t PlayBytes(const Buffer* b) { return static_cast<std::uint32_t>(b->pos >> 32) * b->format.block; }

// The notifications whose offset the cursor moved onto or past, from
// `old_frame` (exclusive) to `new_frame` (inclusive), through the wrap when
// `wrapped`; `whole` when a pass advanced a whole buffer or more (every one).
void Signal(Buffer* b, std::uint32_t old_frame, std::uint32_t new_frame, bool wrapped, bool whole) {
    for (unsigned i = 0; i < b->notify_count; ++i) {
        const std::uint32_t at = b->notifies[i].offset / b->format.block;
        const bool hit = whole || (!wrapped ? old_frame < at && at <= new_frame : at > old_frame || at <= new_frame);
        if (hit) os::EventSet(b->notifies[i].event);
    }
}

void MetaHead(const BufferMeta* m) {
  if (!MusicMeta() || !m || m->head_n == 0) return;
  Log("music_meta  head: %u frames, peak %.1f dB, rms %.1f dB", m->head_n, MetaDb(m->head_peak),
      MetaDb(std::sqrt(m->head_sq / (2.0 * m->head_n))));
}

inline void AdvanceSincePlay(Buffer* b, unsigned count) noexcept {
  if (b->since_play < b->slew) {
    const unsigned rem = b->slew - b->since_play;
    b->since_play += count < rem ? count : rem;
  }
}

inline void StepSlew(Buffer* b, BufferMeta* meta) noexcept {
  if (b->since_play < b->slew) ++b->since_play;
  if (b->slew_left != 0) {
    const float before = b->mix_l;
    b->mix_l += b->slew_step_l;
    b->mix_r += b->slew_step_r;
    if (--b->slew_left == 0) {
      b->mix_l = b->gain_l;
      b->mix_r = b->gain_r;
      b->slew_step_l = 0.0f;
      b->slew_step_r = 0.0f;
    }
    if (meta) MetaJump(meta, before, b->mix_l);
  }
}

inline void RecordSampleMeta(BufferMeta* m, std::int32_t out_l, std::int32_t out_r) {
  std::int32_t mag = out_l < 0 ? -out_l : out_l;
  const std::int32_t mag_r = out_r < 0 ? -out_r : out_r;
  if (mag_r > mag) mag = mag_r;
  if (mag > 32767) mag = 32767;
  m->last[m->last_at++ % 441] = static_cast<std::int16_t>(mag);
  ++m->frames_played;
  if (m->head_n < kMetaHead) {
    if (mag > m->head_peak) m->head_peak = mag;
    m->head_sq += static_cast<double>(out_l) * out_l + static_cast<double>(out_r) * out_r;
    if (++m->head_n == kMetaHead) MetaHead(m);
  }
}

void RecordSilentMeta(BufferMeta* m, unsigned count) {
  m->frames_played += count;
  if (count >= 441) {
    std::memset(m->last, 0, sizeof m->last);
    m->last_at += count;
  } else {
    for (unsigned i = 0; i < count; ++i) m->last[m->last_at++ % 441] = 0;
  }
  if (m->head_n < kMetaHead) {
    const unsigned rem = kMetaHead - m->head_n;
    m->head_n += count < rem ? count : rem;
    if (m->head_n == kMetaHead) MetaHead(m);
  }
}

void FinishMixBuffer(Buffer* b, std::uint64_t start, std::uint64_t pos, std::uint64_t advanced, std::uint32_t total,
                     std::uint64_t end, bool wrapped, bool stopped) {
  if (stopped) {
    // A once-only buffer at its end: stopped, the cursor at 0 (DirectSound's).
    b->playing = false;
    ClearPlaying(b);
    b->pos = 0;
    Signal(b, static_cast<std::uint32_t>(start >> 32), total - 1, false, false);
    return;
  }
  b->pos = pos;
  Signal(b, static_cast<std::uint32_t>(start >> 32), static_cast<std::uint32_t>(pos >> 32), wrapped, advanced >= end);
}

// Fast path 1: silent buffer (gain_l == 0 && gain_r == 0 && slew_left == 0).
// Advances cursor, notifications, and optional MusicMeta in O(1).
void MixSilent(Buffer* b, BufferMeta* meta, unsigned n, std::uint32_t total) {
  const std::uint64_t end = static_cast<std::uint64_t>(total) << 32;
  const std::uint64_t start = b->pos;
  const std::uint64_t adv = static_cast<std::uint64_t>(n) * b->step;
  const std::uint64_t rem = end - start;
  if (!b->looping && adv >= rem) {
    const unsigned mixed = static_cast<unsigned>((rem + b->step - 1) / b->step);
    AdvanceSincePlay(b, mixed);
    if (meta) RecordSilentMeta(meta, mixed);
    FinishMixBuffer(b, start, 0, adv, total, end, false, true);
    return;
  }
  AdvanceSincePlay(b, n);
  if (meta) RecordSilentMeta(meta, n);
  std::uint64_t pos = start + adv;
  bool wrapped = false;
  if (pos >= end) {
    wrapped = true;
    pos %= end;
  }
  FinishMixBuffer(b, start, pos, adv, total, end, wrapped, false);
}

// Fast path 2: 1:1 44.1 kHz 16-bit stereo (the music ring's own format),
// steady gain (no active slew), no MusicMeta telemetry active.
void MixStereo1To1(Buffer* b, std::int32_t* acc, unsigned n, std::uint32_t total, int isa_kind) {
  const std::int16_t* const pcm = reinterpret_cast<const std::int16_t*>(b->data);
  const bool unity = (b->mix_l == 1.0f && b->mix_r == 1.0f);
  const std::uint64_t start = b->pos;
  const std::uint64_t end = static_cast<std::uint64_t>(total) << 32;
  std::uint32_t idx = static_cast<std::uint32_t>(start >> 32);
  unsigned remaining = n;
  unsigned done = 0;
  bool wrapped = false;
  bool stopped = false;
  while (remaining > 0) {
    const std::uint32_t avail = total - idx;
    const unsigned run = remaining < avail ? remaining : avail;
    if (unity) {
      AccumulateS16ToS32(acc + 2 * done, pcm + 2 * idx, 2 * run, isa_kind);
    } else {
      AccumulateStereoGainS16ToS32(acc + 2 * done, pcm + 2 * idx, run, b->mix_l, b->mix_r, isa_kind);
    }
    done += run;
    remaining -= run;
    idx += run;
    if (idx == total) {
      if (!b->looping) {
        stopped = true;
        break;
      }
      wrapped = true;
      idx = 0;
    }
  }
  AdvanceSincePlay(b, done);
  FinishMixBuffer(b, start, static_cast<std::uint64_t>(idx) << 32, static_cast<std::uint64_t>(done) << 32, total, end,
                  wrapped, stopped);
}

// Fast path 3: mono single-interpolation path (interpolates source sample once
// per output frame, then scales by mix_l & mix_r).
void MixMonoResampled(Buffer* b, BufferMeta* meta, std::int32_t* acc, unsigned n, std::uint32_t total) {
  const std::uint64_t end = static_cast<std::uint64_t>(total) << 32;
  const std::uint64_t start = b->pos;
  std::uint64_t pos = start;
  std::uint64_t advanced = 0;
  bool wrapped = false, stopped = false;
  const bool is_16 = (b->format.bits == 16);
  const std::int16_t* const s16 = is_16 ? reinterpret_cast<const std::int16_t*>(b->data) : nullptr;
  const unsigned char* const s8 = is_16 ? nullptr : b->data;
  for (unsigned i = 0; i < n; ++i) {
    const std::uint32_t idx = static_cast<std::uint32_t>(pos >> 32);
    const std::int64_t frac = static_cast<std::int64_t>(pos & 0xFFFFFFFFu);
    std::uint32_t next = idx + 1;
    if (next >= total) next = b->looping ? next - total : idx;
    const int s0 = is_16 ? s16[idx] : ((static_cast<int>(s8[idx]) - 128) << 8);
    const int s1 = is_16 ? s16[next] : ((static_cast<int>(s8[next]) - 128) << 8);
    const int s = s0 + static_cast<int>((static_cast<std::int64_t>(s1 - s0) * frac) >> 32);
    StepSlew(b, meta);
    std::int32_t out_l;
    std::int32_t out_r;
    if (b->mix_l == b->mix_r) {
      out_l = out_r = static_cast<std::int32_t>(std::lrint(s * b->mix_l));
    } else {
      out_l = static_cast<std::int32_t>(std::lrint(s * b->mix_l));
      out_r = static_cast<std::int32_t>(std::lrint(s * b->mix_r));
    }
    acc[2 * i] += out_l;
    acc[2 * i + 1] += out_r;
    if (meta) RecordSampleMeta(meta, out_l, out_r);
    pos += b->step;
    advanced += b->step;
    if (pos >= end) {
      if (!b->looping) {
        stopped = true;
        break;
      }
      wrapped = true;
      while (pos >= end) pos -= end;
    }
  }
  FinishMixBuffer(b, start, pos, advanced, total, end, wrapped, stopped);
}

// General stereo path (resampled, 8-bit stereo, active slew, or MusicMeta).
void MixStereoGeneral(Buffer* b, BufferMeta* meta, std::int32_t* acc, unsigned n, std::uint32_t total) {
  const std::uint64_t end = static_cast<std::uint64_t>(total) << 32;
  const std::uint64_t start = b->pos;
  std::uint64_t pos = start;
  std::uint64_t advanced = 0;
  bool wrapped = false, stopped = false;
  const bool is_16 = (b->format.bits == 16);
  const std::int16_t* const s16 = is_16 ? reinterpret_cast<const std::int16_t*>(b->data) : nullptr;
  const unsigned char* const s8 = is_16 ? nullptr : b->data;
  for (unsigned i = 0; i < n; ++i) {
    const std::uint32_t idx = static_cast<std::uint32_t>(pos >> 32);
    const std::int64_t frac = static_cast<std::int64_t>(pos & 0xFFFFFFFFu);
    std::uint32_t next = idx + 1;
    if (next >= total) next = b->looping ? next - total : idx;
    int l0, l1, r0, r1;
    if (is_16) {
      l0 = s16[2 * idx];
      r0 = s16[2 * idx + 1];
      l1 = s16[2 * next];
      r1 = s16[2 * next + 1];
    } else {
      l0 = (static_cast<int>(s8[2 * idx]) - 128) << 8;
      r0 = (static_cast<int>(s8[2 * idx + 1]) - 128) << 8;
      l1 = (static_cast<int>(s8[2 * next]) - 128) << 8;
      r1 = (static_cast<int>(s8[2 * next + 1]) - 128) << 8;
    }
    const int l = l0 + static_cast<int>((static_cast<std::int64_t>(l1 - l0) * frac) >> 32);
    const int r = r0 + static_cast<int>((static_cast<std::int64_t>(r1 - r0) * frac) >> 32);
    StepSlew(b, meta);
    const std::int32_t out_l = static_cast<std::int32_t>(std::lrint(l * b->mix_l));
    const std::int32_t out_r = static_cast<std::int32_t>(std::lrint(r * b->mix_r));
    acc[2 * i] += out_l;
    acc[2 * i + 1] += out_r;
    if (meta) RecordSampleMeta(meta, out_l, out_r);
    pos += b->step;
    advanced += b->step;
    if (pos >= end) {
      if (!b->looping) {
        stopped = true;
        break;
      }
      wrapped = true;
      while (pos >= end) pos -= end;
    }
  }
  FinishMixBuffer(b, start, pos, advanced, total, end, wrapped, stopped);
}

// One buffer into `acc` (interleaved stereo, `n` frames), the cursor advanced.
void MixInto(Buffer* b, std::int32_t* acc, unsigned n, int isa_kind) {
  const std::uint32_t total = FramesOf(b);
  if (total == 0 || !b->data) return;
  if (b->fresh) {
    b->fresh = false;
    if (MusicLog())
      Log("sound_sdl   buffer %p first mixed at device frame %llu, from its frame %u of %u (%u Hz)",
          static_cast<void*>(b), static_cast<unsigned long long>(g_frames_out), static_cast<unsigned>(b->pos >> 32),
          total, EffectiveRate(b));
  }
  BufferMeta* const meta = (b->slew != 0 && MusicMeta()) ? EnsureMeta(b) : nullptr;
  if (b->gain_l == 0.0f && b->gain_r == 0.0f && b->mix_l == 0.0f && b->mix_r == 0.0f && b->slew_left == 0) {
    MixSilent(b, meta, n, total);
    return;
  }
  if (b->format.bits == 16 && b->format.channels == 2 && b->step == (std::uint64_t{1} << 32) &&
      (b->pos & 0xFFFFFFFFu) == 0 && b->slew_left == 0 && !meta) {
    MixStereo1To1(b, acc, n, total, isa_kind);
    return;
  }
  if (b->format.channels == 1) {
    MixMonoResampled(b, meta, acc, n, total);
    return;
  }
  MixStereoGeneral(b, meta, acc, n, total);
}

// BOF3X_MIX_PCM=<file> (tooling): what the device is given, as it is given -
// 16-bit stereo at kOutRate with no header, frame N of the file the device
// frame the log's "Play at device frame" lines count, less the first's.
// The WAV dump (wav_dump.cpp) is taken before this mixer and cannot show a
// fault made here.
void MixDump(const std::int16_t* out, unsigned frames) {
    static int state = 0;   // 0 not asked yet, 1 writing, 2 off
    static std::FILE* file = nullptr;
    static unsigned since_flush = 0;
    if (state == 0) {
        char path[520];
        const std::uint32_t n = os::GetEnv("BOF3X_MIX_PCM", path, sizeof path);
        file = n != 0 && n < sizeof path ? std::fopen(path, "wb") : nullptr;
        state = file ? 1 : 2;
        if (n != 0)
            Log("sound_sdl   BOF3X_MIX_PCM: the mix %s, from device frame %u", file ? "is written" : "could not be opened",
                static_cast<unsigned>(g_frames_out));
    }
    if (state != 1) return;
    std::fwrite(out, sizeof(std::int16_t) * kOutChannels, frames, file);
    since_flush += frames;
    if (since_flush >= kOutRate / 2) {
        since_flush = 0;
        std::fflush(file);
    }
}

// `n` output frames of the mix into `out`, under the lock.
void RenderLocked(std::int16_t* out, unsigned n) {
  alignas(32) static std::int32_t acc[kChunk * kOutChannels];
  const int isa_kind = ResolveMixIsa();
  while (n) {
    const unsigned m = n < kChunk ? n : kChunk;
    std::memset(acc, 0, sizeof(std::int32_t) * m * kOutChannels);
    for (unsigned w = 0; w < kPool / 64; ++w) {
      std::uint64_t mask = g_playing_mask[w];
      while (mask) {
        const unsigned bit = static_cast<unsigned>(__builtin_ctzll(mask));
        mask &= mask - 1;
        MixInto(&g_pool[(w << 6) + bit], acc, m, isa_kind);
      }
    }
    if (g_once) {
      const unsigned left = g_once_frames - g_once_at;
      const unsigned k = left < m ? left : m;
      const std::int16_t* src = g_once + static_cast<std::size_t>(g_once_at) * kOutChannels;
      AccumulateS16ToS32(acc, src, k * kOutChannels, isa_kind);
      g_once_at += k;
      if (g_once_at == g_once_frames) g_once = nullptr;
    }
    PackS32ToS16(out, acc, m * kOutChannels, isa_kind);
    MixDump(out, m);
    out += m * kOutChannels;
    n -= m;
    g_frames_out += m;
  }
}

// SDL's callback, on its device thread: what the device wants more of.
void SDLCALL Feed(void*, SDL_AudioStream* stream, int additional, int) {
    if (additional <= 0) return;
    static std::int16_t out[kChunk * kOutChannels];
    unsigned frames = static_cast<unsigned>(additional) / (kOutChannels * 2);
    if (static_cast<unsigned>(additional) % (kOutChannels * 2)) ++frames;
    Guard g;
    while (frames) {
        const unsigned m = frames < kChunk ? frames : kChunk;
        RenderLocked(out, m);
        SDL_PutAudioStreamData(stream, out, static_cast<int>(m * kOutChannels * 2));
        frames -= m;
    }
}

// --- The SDL3 device stream -----------------------------------------------------

bool OpenStream(bool quiet) {
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        Log("sound_sdl   SDL_InitSubSystem(AUDIO) failed: %s", SDL_GetError());
        return false;
    }
    g_audio_up = true;
    const SDL_AudioSpec want = {SDL_AUDIO_S16, static_cast<int>(kOutChannels), static_cast<int>(kOutRate)};
    g_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &want, &Feed, nullptr);
    if (!g_stream) {
        Log("sound_sdl   SDL_OpenAudioDeviceStream failed: %s", SDL_GetError());
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        g_audio_up = false;
        return false;
    }
    const SDL_AudioDeviceID dev = SDL_GetAudioStreamDevice(g_stream);
    SDL_AudioSpec have{};
    int sample_frames = 0;
    SDL_GetAudioDeviceFormat(dev, &have, &sample_frames);
    const char* name = SDL_GetAudioDeviceName(dev);
    if (!quiet)
        Log("sound_sdl   device stream open: %s, the device at %d Hz, %d channel(s), format 0x%04X, %d frames a "
            "buffer; our stream %u Hz 16-bit stereo",
            name ? name : "(unnamed)", have.freq, have.channels, static_cast<unsigned>(have.format), sample_frames,
            kOutRate);
    if (!SDL_ResumeAudioStreamDevice(g_stream)) Log("sound_sdl   SDL_ResumeAudioStreamDevice failed: %s", SDL_GetError());
    return true;
}

void CloseStream() {
    if (g_stream) {
        SDL_DestroyAudioStream(g_stream);
        g_stream = nullptr;
    }
    if (g_audio_up) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        g_audio_up = false;
    }
}

// --- The device: IDirectSound ----------------------------------------------------

long __stdcall DevQueryInterface(void* self, const void*, void**) {
    CheckDevice(self, "IDirectSound::QueryInterface");
    Fatal("sound_sdl: IDirectSound::QueryInterface, which the game never calls");
}
unsigned long __stdcall DevAddRef(void* self) {
    CheckDevice(self, "IDirectSound::AddRef");
    Guard g;
    return ++g_device.refs;
}
unsigned long __stdcall DevRelease(void* self) {
    CheckDevice(self, "IDirectSound::Release");
    unsigned left;
    {
        Guard g;
        left = --g_device.refs;
    }
    if (left == 0) {
        CloseStream();   // outside our lock: SDL's thread may be in Feed, waiting for it
        Log("sound_sdl   device released: %u buffers made, %u live at most, %u still live; %llu frames mixed (%.1f s)",
            g_made, g_live_max, g_live, static_cast<unsigned long long>(g_frames_out),
            static_cast<double>(g_frames_out) / kOutRate);
    }
    return left;
}

Buffer* Take() {
    for (unsigned i = 0; i < kPool; ++i)
        if (!g_pool[i].live) {
            Buffer& b = g_pool[i];
            std::memset(&b, 0, sizeof b);
            b.vtable = g_buffer_vtable;
            b.notify_vtable = g_notify_vtable;
            b.live = true;
            b.refs = 1;
            b.fresh = false;
            if (++g_live > g_live_max) g_live_max = g_live;
            ++g_made;
            return &b;
        }
    Fatal("sound_sdl: more than %u buffers live at once", kPool);
}

void Drop(Buffer* b) {
  const unsigned idx = PoolIndex(b);
  delete g_meta[idx];
  g_meta[idx] = nullptr;
  if (b->data) std::free(b->data);
  b->data = nullptr;
  b->live = false;
  b->playing = false;
  ClearPlaying(b);
  --g_live;
}

long __stdcall DevCreateSoundBuffer(void* self, const void* desc, void** out, void* outer) {
    CheckDevice(self, "IDirectSound::CreateSoundBuffer");
    if (!desc || !out) return kInvalidParam;
    if (outer) return kNoAggregation;
    // The game's 32-bit DSBUFFERDESC (design 6.2): size, flags, bytes,
    // reserved, the format's place as a 32-bit word. A caller passing the
    // x64 struct (40 bytes) is refused here, loudly enough to read in the log.
    const std::uint32_t size = U32At(desc, 0x00), flags = U32At(desc, 0x04), bytes = U32At(desc, 0x08),
                        format_place = U32At(desc, 0x10);
    if (size != kDescSize) {
        Log("sound_sdl   CreateSoundBuffer with a descriptor of %u bytes, not the game's 0x24: refused", size);
        return kInvalidParam;
    }
    Guard g;
    if (flags & kCapsPrimary) {
        if (bytes != 0 || format_place != 0) return kInvalidParam;
        Buffer* b = Take();
        b->primary = true;
        b->flags = flags;
        // The primary's format before SetFormat: DirectSound's default, 22,050 Hz 8-bit stereo.
        b->format = Format{1, 2, 2, 8, 0, 22050, 44100};
        PutObject(out, b);
        return kOk;
    }
    if (format_place == 0 || bytes < 4) return kInvalidParam;
    const Format f = ReadFormat(Widen<const void>(format_place));
    if (f.tag != 1 || (f.bits != 8 && f.bits != 16) || f.channels < 1 || f.channels > 2 ||
        f.block != f.channels * f.bits / 8 || f.rate < kFrequencyMin || f.rate > kFrequencyMax)
        Fatal("sound_sdl: a secondary buffer of format tag %u, %u channel(s), %u bits, block %u, %u Hz is not one this "
              "layer mixes", f.tag, f.channels, f.bits, f.block, f.rate);
    if (bytes % f.block) return kInvalidParam;
    unsigned char* data = static_cast<unsigned char*>(std::malloc(bytes));
    if (!data) Fatal("sound_sdl: no memory for a %u-byte buffer", bytes);
    std::memset(data, f.bits == 8 ? 0x80 : 0, bytes);
    Buffer* b = Take();
    b->flags = flags;
    b->format = f;
    b->size = bytes;
    b->data = data;
    b->volume = 0;
    b->pan = 0;
    b->slew = 0;
    b->slew_left = 0;
    b->since_play = 0;
    SetStep(b);
    SetGains(b);
    PutObject(out, b);
    return kOk;
}
long __stdcall DevGetCaps(void* self, void*) {
    CheckDevice(self, "IDirectSound::GetCaps");
    Fatal("sound_sdl: IDirectSound::GetCaps, which the game never calls");
}
long __stdcall DevDuplicateSoundBuffer(void* self, void*, void**) {
    CheckDevice(self, "IDirectSound::DuplicateSoundBuffer");
    Fatal("sound_sdl: IDirectSound::DuplicateSoundBuffer, which the game never calls (the WAV dump refuses it too)");
}
long __stdcall DevSetCooperativeLevel(void* self, void* hwnd, std::uint32_t level) {
    CheckDevice(self, "IDirectSound::SetCooperativeLevel");
    // DSSCL_NORMAL 1 .. DSSCL_WRITEPRIMARY 4; the game asks for EXCLUSIVE (3),
    // which since Vista means the same as PRIORITY. Nothing to do: the
    // mixer is ours and the focus rule is the window's.
    if (level < 1 || level > 4) return kInvalidParam;
    Guard g;
    g_device.cooperative = true;
    g_device.level = level;
    (void)hwnd;
    return kOk;
}
long __stdcall DevCompact(void* self) {
    CheckDevice(self, "IDirectSound::Compact");
    Fatal("sound_sdl: IDirectSound::Compact, which the game never calls");
}
long __stdcall DevGetSpeakerConfig(void* self, std::uint32_t*) {
    CheckDevice(self, "IDirectSound::GetSpeakerConfig");
    Fatal("sound_sdl: IDirectSound::GetSpeakerConfig, which the game never calls");
}
long __stdcall DevSetSpeakerConfig(void* self, std::uint32_t) {
    CheckDevice(self, "IDirectSound::SetSpeakerConfig");
    Fatal("sound_sdl: IDirectSound::SetSpeakerConfig, which the game never calls");
}
long __stdcall DevInitialize(void* self, const void*) {
    CheckDevice(self, "IDirectSound::Initialize");
    return kAlreadyInitialized;
}

// DirectSoundCreate's shape: the slot 0x5C4014 holds this (SoundSdl_Start).
// `out` is &Snd_Device, a 32-bit slot of the image (Snd_Init, sound_rest.cpp).
long __stdcall Create(const void* guid, void** out, void* outer) {
    if (!out) return kInvalidParam;
    if (outer) return kNoAggregation;
    {
        Guard g;
        if (g_device.refs != 0) Fatal("sound_sdl: DirectSoundCreate while the device is live (%u references)", g_device.refs);
    }
    if (guid) Log("sound_sdl   DirectSoundCreate with a device GUID: the default playback device is used all the same");
    if (!OpenStream(false)) {   // outside our lock, as CloseStream is
        Log("sound_sdl   DirectSoundCreate: no audio device could be opened; the game plays silent (Snd_Init's code 100)");
        return kNoDriver;
    }
    Guard g;
    g_device.refs = 1;
    g_device.cooperative = false;
    g_frames_out = 0;
    PutObject(out, &g_device);
    return kOk;
}

// --- The buffer: IDirectSoundBuffer ------------------------------------------------

long __stdcall BufQueryInterface(void* self, const void* iid, void** out) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::QueryInterface");
    if (!iid || !out) return kInvalidParam;
    Guard g;
    if (std::memcmp(iid, kIidNotify, 16) == 0) {
        if (b->primary) {
            std::memset(out, 0, 4);
            return kNoInterface;
        }
        ++b->refs;
        PutObject(out, &b->notify_vtable);
        return kOk;
    }
    if (std::memcmp(iid, kIidUnknown, 16) == 0 || std::memcmp(iid, kIidBuffer, 16) == 0) {
        ++b->refs;
        PutObject(out, b);
        return kOk;
    }
    std::memset(out, 0, 4);
    return kNoInterface;
}
unsigned long __stdcall BufAddRef(void* self) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::AddRef");
    Guard g;
    return ++b->refs;
}
unsigned long __stdcall BufRelease(void* self) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::Release");
    Guard g;
    const unsigned left = --b->refs;
    if (left == 0) Drop(b);
    return left;
}
long __stdcall BufGetCaps(void* self, void* caps) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::GetCaps");
    if (!caps || U32At(caps, 0) != 0x14) return kInvalidParam;   // DSBCAPS: dwSize, dwFlags, dwBufferBytes, dwUnlockTransferRate, dwPlayCpuOverhead
    Guard g;
    const std::uint32_t words[5] = {0x14, b->flags, b->size, 0, 0};
    std::memcpy(caps, words, sizeof words);
    return kOk;
}
long __stdcall BufGetCurrentPosition(void* self, std::uint32_t* play, std::uint32_t* write) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::GetCurrentPosition");
    Guard g;
    const std::uint32_t p = b->primary ? 0 : PlayBytes(b);
    std::uint32_t w = p;
    if (!b->primary && b->playing && b->size) {
        const std::uint64_t lead_frames = static_cast<std::uint64_t>(EffectiveRate(b)) * kWriteLeadMs / 1000;
        w = static_cast<std::uint32_t>((p + lead_frames * b->format.block) % b->size);
    }
    if (play) *play = p;
    if (write) *write = w;
    return kOk;
}
long __stdcall BufGetFormat(void* self, void* format, std::uint32_t size, std::uint32_t* written) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::GetFormat");
    Guard g;
    if (!format) {
        if (!written) return kInvalidParam;
        *written = kFormatSize;
        return kOk;
    }
    if (size < kFormatSize) return kInvalidParam;
    WriteFormat(b->format, format);
    if (written) *written = kFormatSize;
    return kOk;
}
long __stdcall BufGetVolume(void* self, std::int32_t* v) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::GetVolume");
    if (!v) return kInvalidParam;
    Guard g;
    *v = b->volume;
    return kOk;
}
long __stdcall BufGetPan(void* self, std::int32_t* v) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::GetPan");
    if (!v) return kInvalidParam;
    Guard g;
    *v = b->pan;
    return kOk;
}
long __stdcall BufGetFrequency(void* self, std::uint32_t* v) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::GetFrequency");
    if (!v) return kInvalidParam;
    Guard g;
    *v = EffectiveRate(b);   // DirectSound answers the rate in force, the format's for DSBFREQUENCY_ORIGINAL
    return kOk;
}
long __stdcall BufGetStatus(void* self, std::uint32_t* s) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::GetStatus");
    if (!s) return kInvalidParam;
    Guard g;
    *s = b->playing ? kStatusPlaying | (b->looping ? kStatusLooping : 0) : 0;   // never DSBSTATUS_BUFFERLOST
    return kOk;
}
long __stdcall BufInitialize(void* self, void*, const void*) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::Initialize");
    return kAlreadyInitialized;
}
long __stdcall BufLock(void* self, std::uint32_t offset, std::uint32_t bytes, void** first, std::uint32_t* first_bytes,
                       void** second, std::uint32_t* second_bytes, std::uint32_t flags) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::Lock");
    if (b->primary) Fatal("sound_sdl: Lock on the primary buffer, which the game never writes (DSSCL_WRITEPRIMARY)");
    if (!first || !first_bytes) return kInvalidParam;
    Guard g;
    if (flags & kLockFromWriteCursor) {
        std::uint32_t play = 0;
        BufGetCurrentPosition(self, &play, &offset);
    }
    if (flags & kLockEntireBuffer) bytes = b->size;
    if (offset >= b->size || bytes == 0 || bytes > b->size) return kInvalidParam;
    const std::uint32_t n1 = bytes <= b->size - offset ? bytes : b->size - offset;
    *first = b->data + offset;   // the game's own local: a whole pointer
    *first_bytes = n1;
    if (second) *second = n1 < bytes ? b->data : nullptr;
    if (second_bytes) *second_bytes = bytes - n1;
    return kOk;
}
long __stdcall BufPlay(void* self, std::uint32_t, std::uint32_t, std::uint32_t flags) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::Play");
    Guard g;
    b->looping = (flags & kPlayLooping) != 0;
    if (b->primary) {   // the primary "plays" the mix; nothing of its own
        b->playing = true;
        return kOk;
    }
    if (FramesOf(b) == 0) return kInvalidCall;
    b->playing = true;
    MarkPlaying(b);
    b->fresh = true;
    if (b->slew != 0 && MusicMeta()) {
      BufferMeta* const m = EnsureMeta(b);
      *m = BufferMeta{};
      Log("music_meta  play: level %d hundredths of a dB", static_cast<int>(b->volume));
    }
    b->since_play = 0;
    if (b->slew != 0) {   // from nothing: the ring may start in the middle of a wave, and the game may set its level a moment after
        b->mix_l = b->mix_r = 0.0f;
        b->slew_left = kSlewAttack;
        const float inv = 1.0f / static_cast<float>(kSlewAttack);
        b->slew_step_l = b->gain_l * inv;
        b->slew_step_r = b->gain_r * inv;
    }
    if (MusicLog())
        Log("sound_sdl   buffer %p Play at device frame %llu, from its frame %u of %u (%u Hz%s)", static_cast<void*>(b),
            static_cast<unsigned long long>(g_frames_out), static_cast<unsigned>(b->pos >> 32), FramesOf(b), EffectiveRate(b),
            b->looping ? ", looping" : "");
    // A notification at the position played from fires now: the ring's
    // offset-0 event at Music_Start, which fills the second half.
    const std::uint32_t frame = static_cast<std::uint32_t>(b->pos >> 32);
    for (unsigned i = 0; i < b->notify_count; ++i)
        if (b->notifies[i].offset / b->format.block == frame) os::EventSet(b->notifies[i].event);
    return kOk;
}
long __stdcall BufSetCurrentPosition(void* self, std::uint32_t bytes) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::SetCurrentPosition");
    if (b->primary) return kInvalidCall;
    Guard g;
    if (bytes >= b->size) return kInvalidParam;
    b->pos = static_cast<std::uint64_t>(bytes / b->format.block) << 32;
    return kOk;
}
long __stdcall BufSetFormat(void* self, const void* format) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::SetFormat");
    if (!format) return kInvalidParam;
    if (!b->primary) return kInvalidCall;   // DirectSound: a secondary's format is fixed at its creation
    const Format f = ReadFormat(format);
    if (f.tag != 1 || (f.bits != 8 && f.bits != 16) || f.channels < 1 || f.channels > 2 || f.block != f.channels * f.bits / 8)
        return kInvalidParam;
    Guard g;
    b->format = f;
    // Recorded, not applied: since Vista the primary's format does not bind
    // the mixer (docs/wav-dump.md 1), and ours mixes at the music's rate.
    Log("sound_sdl   the primary's format set to %u Hz %u-bit %u channel(s) (recorded; the mix stays %u Hz 16-bit stereo)",
        f.rate, f.bits, f.channels, kOutRate);
    return kOk;
}
long __stdcall BufSetVolume(void* self, std::int32_t v) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::SetVolume");
    if (v < kVolumeMin || v > kVolumeMax) return kInvalidParam;   // DirectSound refuses a level above 0 (Music_SetVolume's note)
    Guard g;
    b->volume = v;
    SetGains(b);
    return kOk;
}
long __stdcall BufSetPan(void* self, std::int32_t v) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::SetPan");
    if (v < kPanLeft || v > kPanRight) return kInvalidParam;
    Guard g;
    b->pan = v;
    SetGains(b);
    return kOk;
}
long __stdcall BufSetFrequency(void* self, std::uint32_t v) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::SetFrequency");
    if (b->primary) return kInvalidCall;
    if (v != 0 && (v < kFrequencyMin || v > kFrequencyMax)) return kInvalidParam;
    Guard g;
    b->frequency = v;
    SetStep(b);
    return kOk;
}
long __stdcall BufStop(void* self) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::Stop");
    Guard g;
    if (b->playing && b->slew != 0 && MusicMeta()) {
      const BufferMeta zero{};
      const BufferMeta* const m = g_meta[PoolIndex(b)] ? g_meta[PoolIndex(b)] : &zero;
      if (m->head_n < kMetaHead) MetaHead(m);
      int peak = 0;
      for (const std::int16_t v : m->last)
        if (v > peak) peak = v;
      Log("music_meta  stop: after %u frames, level %d hundredths of a dB, last 10 ms peak %.1f dB, largest gain step "
          "%.2f dB",
          static_cast<unsigned>(m->frames_played), static_cast<int>(b->volume), MetaDb(peak),
          MetaDb(static_cast<double>(m->jump) * 32768.0));
    }
    b->playing = false;   // the cursor stays: Play resumes from it (Music_Resume's Play with no rewind)
    ClearPlaying(b);
    return kOk;
}
long __stdcall BufUnlock(void* self, void* first, std::uint32_t first_bytes, void* second, std::uint32_t second_bytes) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::Unlock");
    Guard g;
    const unsigned char* const f = static_cast<const unsigned char*>(first);
    const unsigned char* const s = static_cast<const unsigned char*>(second);
    if (!f || f < b->data || f + first_bytes > b->data + b->size) return kInvalidParam;
    if (s && (s < b->data || s + second_bytes > b->data + b->size)) return kInvalidParam;
    return kOk;   // the game wrote the ring's bytes in place; nothing to copy
}
long __stdcall BufRestore(void* self) {
    Buffer* b = Self(self);
    CheckBuffer(b, "IDirectSoundBuffer::Restore");
    return kOk;   // nothing is ever lost
}

// --- The notify facet: IDirectSoundNotify ------------------------------------------

long __stdcall NotQueryInterface(void* self, const void* iid, void** out) {
    Buffer* b = OfNotify(self);
    CheckBuffer(b, "IDirectSoundNotify::QueryInterface");
    return BufQueryInterface(b, iid, out);
}
unsigned long __stdcall NotAddRef(void* self) {
    Buffer* b = OfNotify(self);
    CheckBuffer(b, "IDirectSoundNotify::AddRef");
    return BufAddRef(b);
}
unsigned long __stdcall NotRelease(void* self) {
    Buffer* b = OfNotify(self);
    CheckBuffer(b, "IDirectSoundNotify::Release");
    return BufRelease(b);
}
// The game's own array: `struct Position { std::uint32_t offset; void* event; }`
// (Music_SetNotify, music.cpp), DSBPOSITIONNOTIFY's shape in either width: the
// offset a DWORD, the event after it (+4 at 32 bits, +8 at 64, the padding
// between them never read - on Linux an `unsigned long` offset read it).
struct Position {
    std::uint32_t offset;
    void* event;
};
long __stdcall NotSetNotificationPositions(void* self, std::uint32_t count, const Position* positions) {
    Buffer* b = OfNotify(self);
    CheckBuffer(b, "IDirectSoundNotify::SetNotificationPositions");
    if (count && !positions) return kInvalidParam;
    if (count > kMaxNotify) Fatal("sound_sdl: %u notification positions asked for; this layer keeps %u", count, kMaxNotify);
    Guard g;
    if (b->playing) return kInvalidCall;   // DirectSound: not while the buffer plays
    for (unsigned i = 0; i < count; ++i) {
        if (positions[i].offset >= b->size || positions[i].offset % b->format.block || !positions[i].event) return kInvalidParam;
        b->notifies[i].offset = static_cast<std::uint32_t>(positions[i].offset);
        b->notifies[i].event = positions[i].event;
    }
    b->notify_count = count;
    return kOk;
}

// --- The vtables, DirectSound's order (dsound.h) -----------------------------------------

template <class F>
void* Fn(F* f) { return reinterpret_cast<void*>(f); }

void FillVtables() {
    void** d = g_device_vtable;
    d[0x00 / 4] = Fn(&DevQueryInterface);
    d[0x04 / 4] = Fn(&DevAddRef);
    d[0x08 / 4] = Fn(&DevRelease);
    d[0x0C / 4] = Fn(&DevCreateSoundBuffer);
    d[0x10 / 4] = Fn(&DevGetCaps);
    d[0x14 / 4] = Fn(&DevDuplicateSoundBuffer);
    d[0x18 / 4] = Fn(&DevSetCooperativeLevel);
    d[0x1C / 4] = Fn(&DevCompact);
    d[0x20 / 4] = Fn(&DevGetSpeakerConfig);
    d[0x24 / 4] = Fn(&DevSetSpeakerConfig);
    d[0x28 / 4] = Fn(&DevInitialize);
    void** b = g_buffer_vtable;
    b[0x00 / 4] = Fn(&BufQueryInterface);
    b[0x04 / 4] = Fn(&BufAddRef);
    b[0x08 / 4] = Fn(&BufRelease);
    b[0x0C / 4] = Fn(&BufGetCaps);
    b[0x10 / 4] = Fn(&BufGetCurrentPosition);
    b[0x14 / 4] = Fn(&BufGetFormat);
    b[0x18 / 4] = Fn(&BufGetVolume);
    b[0x1C / 4] = Fn(&BufGetPan);
    b[0x20 / 4] = Fn(&BufGetFrequency);
    b[0x24 / 4] = Fn(&BufGetStatus);
    b[0x28 / 4] = Fn(&BufInitialize);
    b[0x2C / 4] = Fn(&BufLock);
    b[0x30 / 4] = Fn(&BufPlay);
    b[0x34 / 4] = Fn(&BufSetCurrentPosition);
    b[0x38 / 4] = Fn(&BufSetFormat);
    b[0x3C / 4] = Fn(&BufSetVolume);
    b[0x40 / 4] = Fn(&BufSetPan);
    b[0x44 / 4] = Fn(&BufSetFrequency);
    b[0x48 / 4] = Fn(&BufStop);
    b[0x4C / 4] = Fn(&BufUnlock);
    b[0x50 / 4] = Fn(&BufRestore);
    void** n = g_notify_vtable;
    n[0x00 / 4] = Fn(&NotQueryInterface);
    n[0x04 / 4] = Fn(&NotAddRef);
    n[0x08 / 4] = Fn(&NotRelease);
    n[0x0C / 4] = Fn(&NotSetNotificationPositions);
}

// --- The self-test (BOF3X_SHADOW=sound_sdl hosted; BOF3X_SELFTEST_ONLY in bof3x.exe) ---
//
// The objects driven as the game drives them, through their vtables, and the
// mixer pulled by hand (RenderLocked, no device): the slots' 32-bit words,
// the descriptor read, Lock's regions and wrap, a ramp resampled from
// 22,050 Hz (out[k] = 5k exactly), the cursor after each pull, a once-only
// end, a looping wrap, the volume law at -600 (10^-0.3), -10,000 silent, pan
// hard left and -2,000, SetFrequency(44,100) and back to the format's, two
// notifications on a ring (fired at Play, at the half, at the wrap, and only
// then), the notify facet's reference counting, Stop keeping the cursor, two
// full-scale buffers clipped, an 8-bit source centred at 0x80, and the
// refusals DirectSound makes (a level above 0, a position past the end, a
// descriptor of the wrong size). Then the SDL3 device opened and closed once,
// logged, not a failure where this machine has no playback device. Everything
// is put back: every pool entry free, the device's references 0.

#define SDL_CHECK(cond, ...) \
    do {                     \
        if (!(cond)) Fatal("sound_sdl self-test: " __VA_ARGS__); \
    } while (0)

struct TestDesc {
    unsigned char bytes[kDescSize];
};
TestDesc MakeDesc(std::uint32_t flags, std::uint32_t size, std::uint32_t format_place) {
    TestDesc d{};
    const std::uint32_t words[5] = {kDescSize, flags, size, 0, format_place};
    std::memcpy(d.bytes, words, sizeof words);
    return d;
}

template <class F>
F Method(void* object, unsigned offset) {
    void* const* vt;
    std::memcpy(&vt, object, sizeof vt);
    return reinterpret_cast<F>(vt[offset / 4]);
}
using MCall = long(__stdcall*)(void*);
using MStatus = long(__stdcall*)(void*, std::uint32_t*);
using MGetLong = long(__stdcall*)(void*, std::int32_t*);
using MPosition = long(__stdcall*)(void*, std::uint32_t*, std::uint32_t*);
using MValue = long(__stdcall*)(void*, std::uint32_t);
using MLong = long(__stdcall*)(void*, std::int32_t);
using MPlay = long(__stdcall*)(void*, std::uint32_t, std::uint32_t, std::uint32_t);
using MLock = long(__stdcall*)(void*, std::uint32_t, std::uint32_t, void**, std::uint32_t*, void**, std::uint32_t*, std::uint32_t);
using MUnlock = long(__stdcall*)(void*, void*, std::uint32_t, void*, std::uint32_t);
using MCreate = long(__stdcall*)(void*, const void*, void**, void*);
using MQuery = long(__stdcall*)(void*, const void*, void**);
using MPositions = long(__stdcall*)(void*, std::uint32_t, const Position*);
using MFormat = long(__stdcall*)(void*, const void*);
using MCooperate = long(__stdcall*)(void*, void*, std::uint32_t);

void* FromSlot(std::uint32_t word) { return Widen<void>(word); }

// `n` frames pulled from the mixer, as the device would pull them.
void Pull(std::int16_t* out, unsigned n) {
    Guard g;
    RenderLocked(out, n);
}

void Write(void* buf, std::uint32_t offset, const void* src, std::uint32_t n) {
    void* first = nullptr;
    void* second = nullptr;
    std::uint32_t n1 = 0, n2 = 0;
    SDL_CHECK(Method<MLock>(buf, 0x2C)(buf, offset, n, &first, &n1, &second, &n2, 0) == kOk, "Lock(%u, %u) refused", offset, n);
    std::memcpy(first, src, n1);
    if (n2) std::memcpy(second, static_cast<const unsigned char*>(src) + n1, n2);
    SDL_CHECK(Method<MUnlock>(buf, 0x4C)(buf, first, n1, second, n2) == kOk, "Unlock refused");
}

// Tight 1:1 stereo / mono / silent / SIMD clip & cross-ISA parity checks.
void SelfTestFastPaths(void* device, void* ramp, const TestDesc& ring_desc, std::int16_t* out) {
  struct IsaGuard {
    ~IsaGuard() { simd::ClearOverrideIsa(); }
  } isa_guard;

  constexpr unsigned kFrames = 37;  // non-multiple of 8 & 16: exercises SIMD main loops + scalar tail
  std::int16_t stereo_src[kFrames * 2];
  for (unsigned i = 0; i < kFrames; ++i) {
    stereo_src[2 * i] =
        static_cast<std::int16_t>(i == 0 ? -32768 : (i == 1 ? 32767 : static_cast<int>(i) * 700 - 12000));
    stereo_src[2 * i + 1] =
        static_cast<std::int16_t>(i == 0 ? 32767 : (i == 1 ? -32768 : 11000 - static_cast<int>(i) * 650));
  }
  TestDesc st_desc = ring_desc;
  const std::uint32_t st_bytes = kFrames * 4;
  std::memcpy(st_desc.bytes + 8, &st_bytes, sizeof st_bytes);
  std::uint32_t ws1 = 0, ws2 = 0;
  SDL_CHECK(Method<MCreate>(device, 0x0C)(device, st_desc.bytes, reinterpret_cast<void**>(&ws1), nullptr) == kOk &&
                Method<MCreate>(device, 0x0C)(device, st_desc.bytes, reinterpret_cast<void**>(&ws2), nullptr) == kOk,
            "1:1 stereo test buffers");
  void* const st1 = FromSlot(ws1);
  void* const st2 = FromSlot(ws2);
  Write(st1, 0, stereo_src, kFrames * 4);
  Write(st2, 0, stereo_src, kFrames * 4);

  const simd::Isa isas[] = {simd::Isa::Scalar, simd::Isa::Sse2, simd::Isa::Avx2, simd::Isa::Neon};
  std::int16_t gain_ref[kFrames * 2] = {};
  bool have_ref = false;
  for (simd::Isa isa : isas) {
    if (!simd::Supports(isa)) continue;
    simd::SetOverrideIsa(isa);

    // 1:1 unity gain + wrap across 53 frames.
    SDL_CHECK(Method<MLong>(st1, 0x3C)(st1, 0) == kOk && Method<MLong>(st1, 0x40)(st1, 0) == kOk &&
                  Method<MValue>(st1, 0x34)(st1, 0) == kOk && Method<MPlay>(st1, 0x30)(st1, 0, 0, kPlayLooping) == kOk,
              "1:1 unity play (%s)", simd::IsaName(isa));
    Pull(out, 53);
    for (unsigned i = 0; i < 53; ++i) {
      const unsigned j = i % kFrames;
      SDL_CHECK(out[2 * i] == stereo_src[2 * j] && out[2 * i + 1] == stereo_src[2 * j + 1],
                "1:1 unity mismatch (%s) at %u: %d/%d != %d/%d", simd::IsaName(isa), i, out[2 * i], out[2 * i + 1],
                stereo_src[2 * j], stereo_src[2 * j + 1]);
    }
    SDL_CHECK(Method<MCall>(st1, 0x48)(st1) == kOk, "1:1 unity stop");

    // 1:1 attenuated + panned SIMD float-gain accumulate (matches Scalar bit-for-bit).
    SDL_CHECK(Method<MLong>(st1, 0x3C)(st1, -600) == kOk && Method<MLong>(st1, 0x40)(st1, 2000) == kOk &&
                  Method<MValue>(st1, 0x34)(st1, 0) == kOk && Method<MPlay>(st1, 0x30)(st1, 0, 0, 0) == kOk,
              "1:1 gain play (%s)", simd::IsaName(isa));
    Pull(out, kFrames);
    if (!have_ref) {
      std::memcpy(gain_ref, out, sizeof gain_ref);
      have_ref = true;
      const float gl = Gain(-600) * Gain(-2000), gr = Gain(-600);
      for (unsigned i = 0; i < kFrames; ++i) {
        const int el = static_cast<int>(std::lrint(stereo_src[2 * i] * gl));
        const int er = static_cast<int>(std::lrint(stereo_src[2 * i + 1] * gr));
        SDL_CHECK(out[2 * i] == el && out[2 * i + 1] == er, "1:1 gain scalar %u: %d/%d != %d/%d", i, out[2 * i],
                  out[2 * i + 1], el, er);
      }
    } else {
      SDL_CHECK(std::memcmp(out, gain_ref, sizeof gain_ref) == 0, "1:1 gain parity mismatch (%s)", simd::IsaName(isa));
    }

    // SIMD saturating clip across 37 stereo frames (74 lanes: exercises AVX2 permute + SSE2 + tail).
    SDL_CHECK(Method<MLong>(st1, 0x3C)(st1, 0) == kOk && Method<MLong>(st1, 0x40)(st1, 0) == kOk &&
                  Method<MValue>(st1, 0x34)(st1, 0) == kOk && Method<MValue>(st2, 0x34)(st2, 0) == kOk &&
                  Method<MPlay>(st1, 0x30)(st1, 0, 0, 0) == kOk && Method<MPlay>(st2, 0x30)(st2, 0, 0, 0) == kOk,
              "1:1 clip play (%s)", simd::IsaName(isa));
    Pull(out, kFrames);
    for (unsigned i = 0; i < kFrames * 2; ++i) {
      const int sum = static_cast<int>(stereo_src[i]) * 2;
      const int want = sum > 32767 ? 32767 : (sum < -32768 ? -32768 : sum);
      SDL_CHECK(out[i] == want, "SIMD clip (%s) at %u: %d != %d", simd::IsaName(isa), i, out[i], want);
    }

    // g_once SIMD accumulate + tail (19 stereo frames = 38 samples).
    g_once = stereo_src;
    g_once_frames = 19;
    g_once_at = 0;
    Pull(out, 19);
    SDL_CHECK(g_once == nullptr && std::memcmp(out, stereo_src, 19 * 2 * sizeof(std::int16_t)) == 0, "g_once SIMD (%s)",
              simd::IsaName(isa));
  }

  // Silent fast path (-10,000 dB): zero output, exact cursor advance, and once-only stop.
  std::uint32_t status = 99, play = 99;
  SDL_CHECK(Method<MLong>(st1, 0x3C)(st1, kVolumeMin) == kOk && Method<MValue>(st1, 0x34)(st1, 0) == kOk &&
                Method<MPlay>(st1, 0x30)(st1, 0, 0, kPlayLooping) == kOk,
            "silent looping play");
  Pull(out, 53);
  for (unsigned i = 0; i < 53 * 2; ++i) SDL_CHECK(out[i] == 0, "silent looping output[%u] = %d", i, out[i]);
  SDL_CHECK(Method<MPosition>(st1, 0x10)(st1, &play, nullptr) == kOk && play == (53 % kFrames) * 4,
            "silent looping cursor %u", play);
  SDL_CHECK(Method<MCall>(st1, 0x48)(st1) == kOk, "silent looping stop");
  SDL_CHECK(Method<MValue>(st1, 0x34)(st1, 0) == kOk && Method<MPlay>(st1, 0x30)(st1, 0, 0, 0) == kOk,
            "silent once play");
  Pull(out, kFrames + 10);
  SDL_CHECK(Method<MStatus>(st1, 0x24)(st1, &status) == kOk && status == 0 &&
                Method<MPosition>(st1, 0x10)(st1, &play, nullptr) == kOk && play == 0,
            "silent once end: status 0x%X, play %u", status, play);

  // Mono single-interpolation path with asymmetric pan at 22,050 Hz.
  SDL_CHECK(Method<MLong>(ramp, 0x3C)(ramp, 0) == kOk && Method<MLong>(ramp, 0x40)(ramp, -2000) == kOk &&
                Method<MValue>(ramp, 0x44)(ramp, 22050) == kOk && Method<MValue>(ramp, 0x34)(ramp, 0) == kOk &&
                Method<MPlay>(ramp, 0x30)(ramp, 0, 0, 0) == kOk,
            "mono panned play");
  Pull(out, 24);
  const float pan_r = Gain(-2000);
  for (unsigned k = 0; k < 24; ++k) {
    const int s = static_cast<int>(5 * k);
    const int want_r = static_cast<int>(std::lrint(s * pan_r));
    SDL_CHECK(out[2 * k] == s && out[2 * k + 1] == want_r, "mono pan %u: %d/%d != %d/%d", k, out[2 * k], out[2 * k + 1],
              s, want_r);
  }
  SDL_CHECK(Method<MCall>(ramp, 0x48)(ramp) == kOk, "mono panned stop");
  SDL_CHECK(Method<MCall>(st1, 0x08)(st1) == 0 && Method<MCall>(st2, 0x08)(st2) == 0,
            "1:1 stereo test buffers released");
}

void SelfTest() {
    const unsigned live_before = g_live;
    SDL_CHECK(g_device.refs == 0, "the device is live before the test");
    static std::int16_t out[kChunk * kOutChannels * 2];

    // The device into a 32-bit slot word.
    std::uint32_t slot_words[2] = {0xDEADBEEFu, 0xCAFEF00Du};   // the second must stay: a 4-byte write
    SDL_CHECK(std::memcmp(Widen<const void>(Img(kIidNotifyVa)), kIidNotify, 16) == 0,
              "the game's IID_IDirectSoundNotify at 0x%08X is not the one QueryInterface answers", kIidNotifyVa);
    // Create opens the SDL device; the test of that is at the end. Here the
    // device object alone, as a Create that found no device would not make it.
    g_device.refs = 1;
    g_device.cooperative = false;
    PutObject(reinterpret_cast<void**>(&slot_words[0]), &g_device);
    SDL_CHECK(slot_words[0] == Low32(&g_device) && slot_words[1] == 0xCAFEF00Du, "the device's slot word");
    void* const device = FromSlot(slot_words[0]);
    SDL_CHECK(Method<MCooperate>(device, 0x18)(device, nullptr, 3) == kOk, "SetCooperativeLevel(EXCLUSIVE)");
    SDL_CHECK(Method<MCooperate>(device, 0x18)(device, nullptr, 9) == kInvalidParam, "SetCooperativeLevel(9) accepted");

    // The primary: no data, SetFormat recorded.
    std::uint32_t primary_word = 0;
    const TestDesc pdesc = MakeDesc(kCapsPrimary, 0, 0);
    SDL_CHECK(Method<MCreate>(device, 0x0C)(device, pdesc.bytes, reinterpret_cast<void**>(&primary_word), nullptr) == kOk, "the primary");
    void* const primary = FromSlot(primary_word);
    SDL_CHECK(Self(primary)->primary && Self(primary)->data == nullptr, "the primary's shape");
    static unsigned char fmt[kFormatSize];   // static: a format's place is a 32-bit word of the descriptor
    WriteFormat(Format{1, 2, 2, 8, 0, 22050, 44100}, fmt);
    SDL_CHECK(Method<MFormat>(primary, 0x38)(primary, fmt) == kOk, "SetFormat on the primary");
    SDL_CHECK(Self(primary)->format.rate == 22050 && Self(primary)->format.bits == 8, "the primary's format recorded");
    {
        unsigned char back[kFormatSize] = {};
        std::uint32_t written = 0;
        SDL_CHECK(Method<long(__stdcall*)(void*, void*, std::uint32_t, std::uint32_t*)>(primary, 0x14)(primary, back, kFormatSize, &written) == kOk &&
                      written == kFormatSize && std::memcmp(back, fmt, kFormatSize) == 0,
                  "GetFormat reads the primary's format back");
    }
    // A descriptor of the x64 size is refused.
    {
        TestDesc wrong = MakeDesc(kCapsPrimary, 0, 0);
        const std::uint32_t forty = 40;
        std::memcpy(wrong.bytes, &forty, 4);
        std::uint32_t w = 0;
        SDL_CHECK(Method<MCreate>(device, 0x0C)(device, wrong.bytes, reinterpret_cast<void**>(&w), nullptr) == kInvalidParam && w == 0,
                  "a 40-byte descriptor accepted");
    }

    // A 16-bit mono 22,050 Hz buffer of 400 frames holding a ramp s[i] = 10 i.
    static BOF3_IN_WINDOW(unsigned char[kFormatSize], fmt_mono);   // a word of the descriptor names it
    WriteFormat(Format{1, 1, 2, 16, 0, 22050, 44100}, fmt_mono);
    const TestDesc sdesc = MakeDesc(0x180E2, 800, Low32(fmt_mono));
    std::uint32_t words[2] = {0, 0x12345678u};
    SDL_CHECK(Method<MCreate>(device, 0x0C)(device, sdesc.bytes, reinterpret_cast<void**>(&words[0]), nullptr) == kOk && words[1] == 0x12345678u,
              "a secondary buffer, 4 bytes into its slot");
    void* const ramp = FromSlot(words[0]);
    SDL_CHECK(Self(ramp)->size == 800 && Self(ramp)->format.block == 2 && Self(ramp)->refs == 1, "the secondary's shape");
    std::int16_t src[400];
    for (int i = 0; i < 400; ++i) src[i] = static_cast<std::int16_t>(10 * i);
    {
        void* first = nullptr;
        void* second = BOF3_VALUE_IN_POINTER(reinterpret_cast<void*>(1));
        std::uint32_t n1 = 0, n2 = 7;
        SDL_CHECK(Method<MLock>(ramp, 0x2C)(ramp, 0, 800, &first, &n1, &second, &n2, 0) == kOk && first == Self(ramp)->data && n1 == 800 &&
                      second == nullptr && n2 == 0,
                  "Lock(0, 800): one region");
        SDL_CHECK(Method<MUnlock>(ramp, 0x4C)(ramp, first, n1, second, n2) == kOk, "Unlock");
        SDL_CHECK(Method<MLock>(ramp, 0x2C)(ramp, 600, 400, &first, &n1, &second, &n2, 0) == kOk && first == Self(ramp)->data + 600 &&
                      n1 == 200 && second == Self(ramp)->data && n2 == 200,
                  "Lock(600, 400): two regions around the wrap");
        SDL_CHECK(Method<MUnlock>(ramp, 0x4C)(ramp, first, n1, second, n2) == kOk, "Unlock of two regions");
        SDL_CHECK(Method<MLock>(ramp, 0x2C)(ramp, 0, 0, &first, &n1, &second, &n2, kLockEntireBuffer) == kOk && n1 == 800, "DSBLOCK_ENTIREBUFFER");
        SDL_CHECK(Method<MUnlock>(ramp, 0x4C)(ramp, first, n1, second, n2) == kOk, "Unlock of the whole");
        SDL_CHECK(Method<MLock>(ramp, 0x2C)(ramp, 800, 4, &first, &n1, &second, &n2, 0) == kInvalidParam, "Lock past the end accepted");
    }
    Write(ramp, 0, src, 800);
    std::uint32_t status = 99, play = 99, write = 99, freq = 0;
    SDL_CHECK(Method<MStatus>(ramp, 0x24)(ramp, &status) == kOk && status == 0, "status before Play");
    SDL_CHECK(Method<MValue>(ramp, 0x34)(ramp, 0) == kOk && Method<MValue>(ramp, 0x44)(ramp, 22050) == kOk, "SetCurrentPosition / SetFrequency");
    SDL_CHECK(Method<MStatus>(ramp, 0x20)(ramp, &freq) == kOk && freq == 22050, "GetFrequency %u", freq);
    SDL_CHECK(Method<MPlay>(ramp, 0x30)(ramp, 0, 0, 0) == kOk, "Play once");
    SDL_CHECK(Method<MStatus>(ramp, 0x24)(ramp, &status) == kOk && status == kStatusPlaying, "status after Play: 0x%X", status);
    Pull(out, 200);   // 100 source frames consumed
    for (unsigned k = 0; k < 200; ++k)
        SDL_CHECK(out[2 * k] == static_cast<int>(5 * k) && out[2 * k + 1] == static_cast<int>(5 * k), "out[%u] = %d / %d, not %u", k,
                  out[2 * k], out[2 * k + 1], 5 * k);
    SDL_CHECK(Method<MPosition>(ramp, 0x10)(ramp, &play, &write) == kOk && play == 200, "the cursor after 200 output frames: %u", play);
    SDL_CHECK(write == (200 + (22050 * kWriteLeadMs / 1000) * 2) % 800, "the write cursor %u", write);
    Pull(out, 700);   // past the end at output frame 600 of this pull
    SDL_CHECK(Method<MStatus>(ramp, 0x24)(ramp, &status) == kOk && status == 0, "a once-only buffer stops at its end");
    SDL_CHECK(Method<MPosition>(ramp, 0x10)(ramp, &play, &write) == kOk && play == 0 && write == 0, "the cursor at 0 after the end: %u", play);
    // The last frame interpolates toward itself (no next frame to lean on): s[399] = 3,990.
    SDL_CHECK(out[2 * 599] == 3990 && out[2 * 600] == 0 && out[2 * 699] == 0, "the end (%d) and the silence after it (%d, %d)", out[2 * 599],
              out[2 * 600], out[2 * 699]);

    // Looping: 1,000 output frames = 500 source frames = one pass and a quarter.
    SDL_CHECK(Method<MPlay>(ramp, 0x30)(ramp, 0, 0, kPlayLooping) == kOk, "Play looping");
    SDL_CHECK(Method<MStatus>(ramp, 0x24)(ramp, &status) == kOk && status == (kStatusPlaying | kStatusLooping), "status looping 0x%X", status);
    Pull(out, 1000);
    SDL_CHECK(Method<MPosition>(ramp, 0x10)(ramp, &play, nullptr) == kOk && play == 200, "the cursor after a wrap: %u", play);
    SDL_CHECK(out[2 * 800] == 0 && out[2 * 801] == 5 && out[2 * 802] == 10, "the wrap starts the ramp again (%d, %d, %d)", out[2 * 800],
              out[2 * 801], out[2 * 802]);
    // Stop keeps the cursor; Play goes on from it.
    SDL_CHECK(Method<MCall>(ramp, 0x48)(ramp) == kOk, "Stop");
    SDL_CHECK(Method<MPosition>(ramp, 0x10)(ramp, &play, &write) == kOk && play == 200 && write == 200, "Stop keeps the cursor (%u, %u)", play, write);
    Pull(out, 10);
    SDL_CHECK(out[0] == 0 && Method<MPosition>(ramp, 0x10)(ramp, &play, nullptr) == kOk && play == 200, "a stopped buffer is silent and still");
    SDL_CHECK(Method<MPlay>(ramp, 0x30)(ramp, 0, 0, kPlayLooping) == kOk, "Play again");
    Pull(out, 2);
    SDL_CHECK(out[0] == 1000 && out[2] == 1005, "Play resumes from the cursor (%d, %d)", out[0], out[2]);

    // The volume law and the pan.
    std::int32_t got = 1;
    SDL_CHECK(Method<MLong>(ramp, 0x3C)(ramp, 1) == kInvalidParam && Method<MLong>(ramp, 0x3C)(ramp, -10001) == kInvalidParam, "a level outside -10,000..0 accepted");
    SDL_CHECK(Method<MLong>(ramp, 0x3C)(ramp, -600) == kOk && Method<MGetLong>(ramp, 0x18)(ramp, &got) == kOk && got == -600, "SetVolume / GetVolume");
    SDL_CHECK(Method<MValue>(ramp, 0x34)(ramp, 200) == kOk, "SetCurrentPosition(200)");
    Pull(out, 2);
    {
        const int want = static_cast<int>(std::lrint(1000 * std::pow(10.0, -0.3)));   // 501
        SDL_CHECK(out[0] == want && out[1] == want, "-600 hundredths: %d, not %d", out[0], want);
    }
    SDL_CHECK(Method<MLong>(ramp, 0x3C)(ramp, kVolumeMin) == kOk, "SetVolume(-10000)");
    Pull(out, 2);
    SDL_CHECK(out[0] == 0 && out[1] == 0, "-10,000 is silence (%d)", out[0]);
    SDL_CHECK(Method<MLong>(ramp, 0x3C)(ramp, 0) == kOk, "SetVolume(0)");
    SDL_CHECK(Method<MLong>(ramp, 0x40)(ramp, 10001) == kInvalidParam, "a pan past 10,000 accepted");
    SDL_CHECK(Method<MLong>(ramp, 0x40)(ramp, kPanLeft) == kOk && Method<MGetLong>(ramp, 0x1C)(ramp, &got) == kOk && got == kPanLeft, "SetPan / GetPan");
    SDL_CHECK(Method<MValue>(ramp, 0x34)(ramp, 200) == kOk, "SetCurrentPosition(200)");
    Pull(out, 2);
    SDL_CHECK(out[0] == 1000 && out[1] == 0, "pan hard left: %d / %d", out[0], out[1]);
    SDL_CHECK(Method<MLong>(ramp, 0x40)(ramp, 2000) == kOk && Method<MValue>(ramp, 0x34)(ramp, 200) == kOk, "SetPan(2000)");
    Pull(out, 2);
    SDL_CHECK(out[0] == 100 && out[1] == 1000, "pan 2,000 (-20 dB on the left): %d / %d", out[0], out[1]);
    SDL_CHECK(Method<MLong>(ramp, 0x40)(ramp, 0) == kOk, "SetPan(0)");
    // The frequency: at 44,100 the ramp passes one to one; 0 is the format's.
    SDL_CHECK(Method<MValue>(ramp, 0x44)(ramp, 44100) == kOk && Method<MValue>(ramp, 0x34)(ramp, 0) == kOk, "SetFrequency(44100)");
    Pull(out, 4);
    SDL_CHECK(out[0] == 0 && out[2] == 10 && out[4] == 20 && out[6] == 30, "44,100 Hz passes the ramp (%d %d %d %d)", out[0], out[2], out[4], out[6]);
    SDL_CHECK(Method<MValue>(ramp, 0x44)(ramp, 0) == kOk && Method<MStatus>(ramp, 0x20)(ramp, &freq) == kOk && freq == 22050, "SetFrequency(0) is the format's: %u", freq);
    SDL_CHECK(Method<MValue>(ramp, 0x44)(ramp, 50) == kInvalidParam, "a frequency below 100 accepted");
    SDL_CHECK(Method<MValue>(ramp, 0x34)(ramp, 800) == kInvalidParam, "a position at the end accepted");
    SDL_CHECK(Method<MCall>(ramp, 0x50)(ramp) == kOk, "Restore");
    SDL_CHECK(Method<MCall>(ramp, 0x48)(ramp) == kOk, "Stop");

    // A ring with two notifications, the music's shape: 16-bit stereo 44,100,
    // 1,000 frames (4,000 bytes), events at 0 and 2,000.
    static BOF3_IN_WINDOW(unsigned char[kFormatSize], fmt_ring);   // a word of the descriptor names it
    WriteFormat(Format{1, 2, 4, 16, 0, 44100, 176400}, fmt_ring);
    const TestDesc rdesc = MakeDesc(0x181E0, 4000, Low32(fmt_ring));
    std::uint32_t ring_word = 0;
    SDL_CHECK(Method<MCreate>(device, 0x0C)(device, rdesc.bytes, reinterpret_cast<void**>(&ring_word), nullptr) == kOk, "the ring");
    void* const ring = FromSlot(ring_word);
    std::uint32_t notify_word = 0;
    SDL_CHECK(Method<MQuery>(ring, 0x00)(ring, kIidNotify, reinterpret_cast<void**>(&notify_word)) == kOk && notify_word != 0 &&
                  notify_word != ring_word && Self(ring)->refs == 2,
              "QueryInterface(IID_IDirectSoundNotify)");
    {
        const unsigned char other[16] = {1, 2, 3};
        std::uint32_t w = 7;
        SDL_CHECK(Method<MQuery>(ring, 0x00)(ring, other, reinterpret_cast<void**>(&w)) == kNoInterface && w == 0, "an unknown IID answered");
    }
    void* const notify = FromSlot(notify_word);
    // Auto-reset and unset, as Music_SetNotify makes the game's two.
    os::Event e0 = os::EventCreate(false, false), e1 = os::EventCreate(false, false);
    SDL_CHECK(e0 && e1, "EventCreate");
    const Position positions[2] = {{0, e0}, {2000, e1}};
    SDL_CHECK(Method<MPositions>(notify, 0x0C)(notify, 2, positions) == kOk && Self(ring)->notify_count == 2, "SetNotificationPositions");
    auto fired = [](os::Event e) { return os::EventWait(e, 0) == os::WaitResult::Signalled; };
    SDL_CHECK(!fired(e0) && !fired(e1), "an event fired before Play");
    SDL_CHECK(Method<MValue>(ring, 0x34)(ring, 0) == kOk && Method<MPlay>(ring, 0x30)(ring, 0, 0, kPlayLooping) == kOk, "the ring plays");
    SDL_CHECK(fired(e0) && !fired(e1), "Play at 0 fires the offset-0 event and not the half's");
    SDL_CHECK(Method<MPositions>(notify, 0x0C)(notify, 2, positions) == kInvalidCall, "SetNotificationPositions while playing accepted");
    Pull(out, 400);   // 1,600 bytes: short of the half
    SDL_CHECK(!fired(e0) && !fired(e1), "an event fired before the half");
    Pull(out, 200);   // 2,400 bytes: past the half
    SDL_CHECK(!fired(e0) && fired(e1), "the half's event alone fires as the cursor passes 2,000");
    Pull(out, 500);   // 4,400 bytes: wrapped to 400
    SDL_CHECK(fired(e0) && !fired(e1), "the wrap fires the offset-0 event alone");
    SDL_CHECK(Method<MPosition>(ring, 0x10)(ring, &play, nullptr) == kOk && play == 400, "the ring's cursor after the wrap: %u", play);
    SDL_CHECK(Method<MCall>(ring, 0x48)(ring) == kOk, "the ring stopped");
    // Release order as Music_Release: the buffer, then the notify facet.
    SDL_CHECK(Method<MCall>(ring, 0x08)(ring) == 1 && Self(ring)->live, "the ring's first Release leaves the facet's reference");
    SDL_CHECK(Method<MCall>(notify, 0x08)(notify) == 0 && !Self(ring)->live && Self(ring)->data == nullptr, "the facet's Release frees the ring");
    os::EventClose(e0);
    os::EventClose(e1);

    // Two full-scale buffers clip; an 8-bit source is centred at 0x80.
    static BOF3_IN_WINDOW(unsigned char[kFormatSize], fmt_8);   // a word of the descriptor names it
    WriteFormat(Format{1, 1, 1, 8, 0, 44100, 44100}, fmt_8);
    const TestDesc d8 = MakeDesc(0x180E2, 4, Low32(fmt_8));
    std::uint32_t w8 = 0;
    SDL_CHECK(Method<MCreate>(device, 0x0C)(device, d8.bytes, reinterpret_cast<void**>(&w8), nullptr) == kOk, "an 8-bit buffer");
    void* const eight = FromSlot(w8);
    const unsigned char eight_src[4] = {0x80, 0xFF, 0x00, 0x80};
    Write(eight, 0, eight_src, 4);
    SDL_CHECK(Method<MPlay>(eight, 0x30)(eight, 0, 0, 0) == kOk, "the 8-bit buffer plays");
    Pull(out, 4);
    SDL_CHECK(out[0] == 0 && out[2] == 0x7F00 && out[4] == -0x8000 && out[6] == 0, "8-bit samples: %d %d %d %d", out[0], out[2], out[4], out[6]);
    {
        std::int16_t loud[4] = {32767, 32767, -32768, -32768};
        const TestDesc dl = MakeDesc(0x180E2, 8, Low32(fmt_mono));
        std::uint32_t wa = 0, wb = 0;
        SDL_CHECK(Method<MCreate>(device, 0x0C)(device, dl.bytes, reinterpret_cast<void**>(&wa), nullptr) == kOk &&
                      Method<MCreate>(device, 0x0C)(device, dl.bytes, reinterpret_cast<void**>(&wb), nullptr) == kOk,
                  "two loud buffers");
        void* const a = FromSlot(wa);
        void* const b = FromSlot(wb);
        Write(a, 0, loud, 8);
        Write(b, 0, loud, 8);
        SDL_CHECK(Method<MValue>(a, 0x44)(a, 44100) == kOk && Method<MValue>(b, 0x44)(b, 44100) == kOk, "at 44,100");
        SDL_CHECK(Method<MPlay>(a, 0x30)(a, 0, 0, 0) == kOk && Method<MPlay>(b, 0x30)(b, 0, 0, 0) == kOk, "both play");
        Pull(out, 4);
        SDL_CHECK(out[0] == 32767 && out[2] == 32767 && out[4] == -32768 && out[6] == -32768, "the sum clips (%d %d %d %d)", out[0], out[2], out[4], out[6]);
        SDL_CHECK(Method<MCall>(a, 0x08)(a) == 0 && Method<MCall>(b, 0x08)(b) == 0, "the loud buffers released");
    }
    SelfTestFastPaths(device, ramp, rdesc, out);

    SDL_CHECK(Method<MCall>(eight, 0x08)(eight) == 0, "the 8-bit buffer released");
    SDL_CHECK(Method<MCall>(ramp, 0x08)(ramp) == 0, "the ramp released");
    SDL_CHECK(Method<MCall>(primary, 0x08)(primary) == 0, "the primary released");
    SDL_CHECK(Method<MCall>(device, 0x08)(device) == 0, "the device released");
    SDL_CHECK(g_live == live_before && g_device.refs == 0 && g_stream == nullptr, "not everything was put back (%u live)", g_live);
    for (unsigned w = 0; w < kPool / 64; ++w)
      SDL_CHECK(g_playing_mask[w] == 0, "g_playing_mask[%u] = 0x%llX after release", w,
                static_cast<unsigned long long>(g_playing_mask[w]));

    // A sound of ours (SoundSdl_PlayOnce): refused with no stream; mixed once
    // from its start, across two passes, then gone.
    {
        static const std::int16_t once[6] = {100, -100, 200, -200, 300, -300};
        SDL_CHECK(!SoundSdl_PlayOnce(once, 3) && g_once == nullptr, "PlayOnce took a sound with no stream open");
        g_once = once;
        g_once_frames = 3;
        g_once_at = 0;
        std::int16_t out[8];
        Pull(out, 2);
        SDL_CHECK(out[0] == 100 && out[1] == -100 && out[2] == 200 && out[3] == -200 && g_once == once,
                  "the once-only sound's first pass (%d %d %d %d)", out[0], out[1], out[2], out[3]);
        Pull(out, 4);
        bool rest = out[0] == 300 && out[1] == -300 && g_once == nullptr;
        for (int i = 2; i < 8; ++i) rest = rest && out[i] == 0;
        SDL_CHECK(rest, "the once-only sound's end (%d %d %d %d)", out[0], out[1], out[2], out[3]);
    }

    // The SDL3 device itself, once: opened as Create opens it, closed as Release
    // does - in bof3x.exe only. Hosted, this runs inside DllMain under the
    // loader lock, where SDL's audio start (a device thread, COM) deadlocked
    // the 2026-11-01 run; in play Create is called from Snd_Init on the game's
    // thread, never under that lock.
    if (!IsExeHost()) {
        Log("sound_sdl   self-test: the objects and the mixer as described above, 0 mismatches; the SDL3 device is not "
            "opened under DllMain's loader lock (bof3x.exe's self-test opens it)");
        g_frames_out = 0;
        g_made = 0;
        g_live_max = 0;
        return;
    }
    const bool opened = OpenStream(true);
    if (opened) {
        const SDL_AudioDeviceID dev = SDL_GetAudioStreamDevice(g_stream);
        SDL_AudioSpec have{};
        int sample_frames = 0;
        SDL_GetAudioDeviceFormat(dev, &have, &sample_frames);
        const char* name = SDL_GetAudioDeviceName(dev);
        CloseStream();
        Log("sound_sdl   self-test: the objects and the mixer as described above, 0 mismatches; the SDL3 playback device "
            "opened and closed (%s, %d Hz, %d channel(s), %d frames a buffer)",
            name ? name : "(unnamed)", have.freq, have.channels, sample_frames);
    } else {
        Log("sound_sdl   self-test: the objects and the mixer as described above, 0 mismatches; no SDL3 playback device on "
            "this machine (%s): in play the game would run silent, as without DirectSound", SDL_GetError());
    }
    g_frames_out = 0;
    g_made = 0;
    g_live_max = 0;
}

}  // namespace

// --- The start-up -------------------------------------------------------------------

bool SoundSdl_On() { return g_on; }

bool SoundSdl_PlayOnce(const std::int16_t* stereo, unsigned frames) {
    if (!stereo || frames == 0) Fatal("SoundSdl_PlayOnce: no samples");
    Guard g;
    if (!g_stream) return false;
    g_once = stereo;
    g_once_frames = frames;
    g_once_at = 0;
    return true;
}

bool SoundSdl_MusicMeta() { return MusicMeta(); }

void SoundSdl_SlewVolume(void* buffer, unsigned frames) {
    if (!InPool(buffer)) return;
    Guard g;
    Buffer* const b = Self(buffer);
    if (b->live) b->slew = frames;
}

bool SoundSdl_Write(void* buffer, unsigned offset, const void* bytes, unsigned size) {
    if (!InPool(buffer)) return false;
    Guard g;
    Buffer* const b = Self(buffer);
    if (!b->live || !b->data || offset > b->size || size > b->size - offset) return false;
    std::memcpy(b->data + offset, bytes, size);
    return true;
}

bool SoundSdl_IsCreate(const void* fn) { return fn == reinterpret_cast<const void*>(&Create); }

void SoundSdl_Start() {
    static bool vtables_made = false;
    if (!vtables_made) {
        vtables_made = true;
        FillVtables();
    }
    if (g_patched) Fatal("sound_sdl: SoundSdl_Start twice");
    g_patched = true;
    static_assert(sizeof(Position) == 2 * sizeof(void*), "DSBPOSITIONNOTIFY's shape, the game's Position struct");
    static_assert(offsetof(Buffer, vtable) == 0, "the vtable pointer first");

    const char* selftest_only = std::getenv("BOF3X_SELFTEST_ONLY");
    if (IsExeHost() ? selftest_only && selftest_only[0] : WantsShadow("sound_sdl")) SelfTest();

    // The slot: 0x5C4014 holds DSOUND.dll's DirectSoundCreate (hosted, the
    // loader's; in bof3x.exe, BindSlots'). The switch is a PatchBytes of
    // that word to our Create - the code name SoundSdl, which BOF3X_OFF and,
    // hosted, BOF3X_ORIGINAL turn off, leaving Windows' DirectSound in the
    // slot for the owner's A/B listen. `expected` is the word as it stands:
    // the function differs per machine and per host.
    constexpr std::uint32_t kSlotVa = Imp_DirectSoundCreate_addr;
    unsigned char now[4], ours[4];
    std::memcpy(now, Widen<const void>(Img(kSlotVa)), 4);
    const std::uint32_t create = OwnCode(&Create);
    std::memcpy(ours, &create, 4);
    std::uint32_t before;
    std::memcpy(&before, now, 4);
    if (before == 0) Fatal("sound_sdl: the import slot 0x%08X is empty: SoundSdl_Start before it is bound", (unsigned)kSlotVa);
    g_on = PatchBytes("SoundSdl", kSlotVa, now, ours, 4);
    if (!g_on && sizeof(void*) == 8) {
        // The 64-bit build has no DirectSound path (the header comment): the
        // switch is ignored, said once, and the slot bound all the same.
        Log("DIV-0201    SoundSdl: off was asked for, but the 64-bit build has no DirectSound path; the switch is ignored and the "
            "sound output is SDL3's");
        void* const slot = Widen<void>(Img(kSlotVa));
        os::ProtSave old;
        if (!os::MemProtect(slot, 4, os::Prot::ReadWrite, &old)) Fatal("sound_sdl: MemProtect(0x%08X) failed, error %lu", (unsigned)kSlotVa, (unsigned long)os::LastError());
        std::memcpy(slot, ours, 4);
        os::MemRestore(slot, 4, old);
        g_on = true;
    }
    std::uint32_t after;
    std::memcpy(&after, Widen<const void>(Img(kSlotVa)), 4);
    if (g_on && after != create) Fatal("sound_sdl: the import slot 0x%08X reads 0x%08X after the patch, not our Create 0x%08X", (unsigned)kSlotVa, after, create);
    if (!g_on && after != before) Fatal("sound_sdl: the import slot 0x%08X changed under a switch that is off", (unsigned)kSlotVa);
    Log("DIV-0201    sound output: %s (the DirectSoundCreate slot 0x%08X holds 0x%08X; SDL %d.%d.%d)",
        g_on ? "SDL3, objects of ours with DirectSound-shaped vtables and one device stream at 44,100 Hz 16-bit stereo"
             : "Windows' DirectSound (SoundSdl off)",
        (unsigned)kSlotVa, after, SDL_VERSIONNUM_MAJOR(SDL_GetVersion()), SDL_VERSIONNUM_MINOR(SDL_GetVersion()),
        SDL_VERSIONNUM_MICRO(SDL_GetVersion()));
}

}  // namespace bof3
