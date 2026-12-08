// Recomp Achievements (IDEAS I76; docs/achievements-recomp.md): the game's
// side of RecompLauncher's achievements, through the library rl_achievements
// (docs/THIRD_PARTY.md section 9). The port fires named events where things
// happen; the list RecompLauncher hosts maps each name to an achievement, so
// a list can change without a release.
//
// On only when BOF3X_ACHIEVEMENTS=recomp (the launcher's achievements=recomp,
// sent only when RecompLauncher started it) and only in our own WinMain:
// under BOF3X_ORIGINAL=Game_WinMain nothing here runs. Started outside
// RecompLauncher the library itself does nothing, unless RL_ACH_TEST names a
// list (its Test Mode, which logs each event against that list).
#pragma once

namespace bof3 {

// Once, at the top of our Game_WinMain: reads BOF3X_ACHIEVEMENTS (unset or
// "none": off; "recomp": on; anything else is a Fatal - this release has no
// RetroAchievements client) and, when on, starts the library and tells it
// whether a cheat is on (rl_ach_casual). Cheats_Inject has run by then.
void Achievements_Start();

// Once per game logic frame (the WinMain loop, after the tasks ran).
void Achievements_Frame();

// A save slot was loaded into the block (LoadMenu_Read's good checksum).
void Achievements_SaveLoaded();

// A quicksave was restored (snapshot.cpp DoLoad's success): a save state, so
// the session's unlocks are Casual from here, and the block is a loaded one.
void Achievements_Quickloaded();

// GameMode5_Leave, on the way back to the field, before EventBattle_Id is
// cleared: `event_id` is the event fight's id (1..55, 0 for a random battle)
// and `end_flags` Battle_EndFlags (0x904AE8), whose bit 1 is the win. Fires
// fight_won_<id> for an event fight won.
void Achievements_BattleOver(unsigned event_id, unsigned end_flags);

}  // namespace bof3
