// The sound output through SDL3 (DIV-0201; docs/x64-build-design.md 6.3):
// objects of ours with DirectSound-shaped vtables - a device, its buffers,
// each buffer's notify facet - in the slots the game keeps DirectSound's
// pointers in, and one SDL3 device stream fed by a mixer of ours that sums
// every playing buffer at its frequency, volume and pan. The game's 54
// vtable calls (sound_callees.h Method<>) reach them unchanged, as the
// render shim's objects stand in front of Direct3D 11 (render_shim.cpp).
//
// Bound by one PatchBytes on the DirectSoundCreate import slot 0x5C4014
// (Imp_DirectSoundCreate): the code name `SoundSdl`, so BOF3X_OFF=SoundSdl
// (the launcher's off=) and, hosted, BOF3X_ORIGINAL=SoundSdl leave the slot
// on Windows' DirectSound for the owner's A/B listen. On the 64-bit build
// there is no DirectSound path (its objects take x64 descriptors and 64-bit
// out-pointers the game does not pass), so the switch is ignored there with
// a log line and the slot is bound to ours regardless.
#pragma once

#include <cstdint>

namespace bof3 {

// Both hosts, once the import slot holds a function (hosted: the loader
// bound it before DllMain; bof3x.exe: after BindSlots): the switch and the
// slot. Runs the layer's self-test where the other hosted modules run theirs
// (BOF3X_SHADOW=sound_sdl, or the exe host's BOF3X_SELFTEST_ONLY).
void SoundSdl_Start();

// True when the slot was bound to our Create.
bool SoundSdl_On();

// A sound of ours, not the game's: `frames` of 44,100 Hz 16-bit stereo added
// to the mix once, from its start, at full level. A call while one plays
// takes its place. The samples are read on the device's thread until the
// sound ends, so they must stay where they are. False, and nothing played,
// when the device stream is not open (no device, the game has not made its
// DirectSound object yet, or Windows' DirectSound has the slot).
bool SoundSdl_PlayOnce(const std::int16_t* stereo, unsigned frames);

// True when `fn` is our Create: the WAV dump asks before it wraps the slot's
// function (wav_dump.cpp), as it checks for DSOUND.dll's own export.
bool SoundSdl_IsCreate(const void* fn);

// DIV-0173 as amended 2026-12-14: a SetVolume or SetPan on `buffer` while it
// plays is reached over `frames` output frames in a straight line, not in
// one step (0, a buffer's first state: in one step, as DirectSound). Nothing
// when `buffer` is no buffer of this device's (a self-test's).
void SoundSdl_SlewVolume(void* buffer, unsigned frames);

// `size` bytes at `offset` of `buffer`'s data replaced by `bytes`, from any
// thread (the mixer's lock): the music's second thread bringing the rest of
// a stream's first half (music_seq.h FirstGo). False, nothing written, when
// `buffer` is no live buffer of this device's or the range is not inside it.
bool SoundSdl_Write(void* buffer, unsigned offset, const void* bytes, unsigned size);

// BOF3X_MUSIC_META=1 (tooling, sound_sdl.cpp MusicMeta): on.
bool SoundSdl_MusicMeta();

}  // namespace bof3
