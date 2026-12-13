// The notices' sound (docs/achievements-round.md stage D, step D-5; DIV-0257):
// one hit of a drum of the PlayStation's own music bank, played high through
// the SPU model with the game's reverb, when an achievement's card comes on.
//
// The repository holds the recipe only (which bank, which program and note,
// the pitch). The sample is the player's, read from the importer's cache
// (BOF3X_CACHE) at the first sound. An install with no PlayStation bank
// plays nothing, and says so once in the log.
#pragma once

namespace bof3 {

// The sound, once, from its start; a call while it plays starts it again.
// The loop's thread. The first call reads the bank and makes the samples.
void NoticeSound_Play();

}  // namespace bof3
