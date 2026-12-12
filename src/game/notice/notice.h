// The game's notice queue (docs/achievements-round.md stage D, step D-1):
// common/notice_queue.h's queue on the loop's real-time clock, with each
// change written to the log. Nothing is drawn yet: the draw step is D-2, and
// it reads Notice_Queue().
//
// Only in our own WinMain, as Achievements_Frame is: under
// BOF3X_ORIGINAL=Game_WinMain nothing here runs. All calls are the loop's
// thread's.
#pragma once

#include <cstdint>

#include "common/notice_place.h"
#include "common/notice_queue.h"

namespace bof3 {

// Once, before the loop: reads BOF3X_NOTICES (the launcher's notices=,
// common/notice_place.h: a corner, or off; unset is bottom-left; any other
// word is a Fatal). Off: nothing is drawn or sounded, the calls below do
// nothing, and BOF3X_NOTICE_TEST is not read. Then reads BOF3X_NOTICE_TEST. Unset: nothing. "1": a
// fixed list of made-up notices, one of each kind of achievements-round.md
// D1 and a run of six cards, is fed to the queue from the first frame, with
// no server and no achievements setting. Anything else is a Fatal.
void Notice_Start();

// The setting, after Notice_Start. A poster that would fetch a picture for a
// notice asks Notice_Off first.
bool Notice_Off();
bof3x::NoticePlace Notice_Place();

// Once a pass of the loop, paused or not: the queue's times are real time,
// not game frames (D2 item 7).
void Notice_Frame();

// A Card, a BigCard or a Line joins the queue (any other kind is a Fatal).
void Notice_Post(Notice notice);
// A Progress or Challenge mark is shown or gets new words (any other kind is a Fatal).
void Notice_MarkShow(Notice notice);
void Notice_MarkHide(NoticeKind kind, std::uint32_t id);

// A picture file came to a poster's cache: a notice on show is drawn again
// with it. The count goes up by one each call; the draw step reads it.
void Notice_PicturesChanged();
unsigned Notice_PictureCount();

// For the draw step: what is shown now.
const NoticeQueue& Notice_Queue();

}  // namespace bof3
