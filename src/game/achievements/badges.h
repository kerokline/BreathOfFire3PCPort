// The badge cache (docs/achievements-round.md stage D, step D-3; the owner's
// call of 2026-12-12): RetroAchievements' badge pictures, fetched by the game
// in the background while it is played, and read from disk by the notices.
//
// Why in play: the list of a set's badges comes only with the set's load, and
// a load starts a RetroAchievements session. In play that session is real;
// in the launcher's account run it would show the player as playing. So the
// game fetches what the cache lacks after the set is ready, one picture at a
// time, on the library's own request threads. Play never waits for one: a
// notice shows a star until its file is there.
//
// The cache is <BOF3X_RA_DIR>/retroachievements/badges/, beside the token
// and not in the game folder. A picture is written under another name and
// renamed when whole. All calls but the request's answer are the loop's thread's.
#pragma once

#include <string>

namespace bof3 {

// The cache's folder for the home `dir` (UTF-8), as a UTF-8 path.
std::string Badges_Folder(const std::string& dir);

// Once, when RetroAchievements starts in play: makes the folder. `user_agent`
// is sent with each request (the library's own, rl_ra_user_agent).
void Badges_Start(const std::string& dir, const char* user_agent);

// A picture a notice or the set's list names: fetched later if the cache
// does not hold it. `soon`: before the ones that wait (a notice shown now).
// An address that common/badge_names.h refuses is left out.
void Badges_Want(const char* url, bool soon = false);

// Once a pass of the loop: takes an answer that came, starts the next request.
void Badges_Frame();

// The account run's sign-in: the empty folder. Its sign-out: the folder and
// every picture in it go with the token.
void Badges_MakeFolder(const std::string& dir);
void Badges_Delete(const std::string& dir);

}  // namespace bof3
