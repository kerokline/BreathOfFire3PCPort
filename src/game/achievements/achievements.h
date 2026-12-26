// Recomp Achievements (IDEAS I76; docs/achievements-recomp.md): the game's
// side of RecompLauncher's achievements, through the library rl_achievements
// (docs/THIRD_PARTY.md section 9). The port fires named events where things
// happen; the list RecompLauncher hosts maps each name to an achievement, so
// a list can change without a release.
//
// On only when BOF3X_ACHIEVEMENTS=recomp or both (the launcher's achievements=,
// sent only when RecompLauncher started it) and only in our own WinMain:
// under BOF3X_ORIGINAL=Game_WinMain nothing here runs. Started outside
// RecompLauncher the library itself does nothing, unless RL_ACH_TEST names a
// list (its Test Mode, which logs each event against that list).
#pragma once

namespace bof3 {

// Once, at the top of our Game_WinMain: reads BOF3X_ACHIEVEMENTS (unset or
// "none": off; "recomp": Recomp Achievements; "retroachievements": the
// PlayStation set in casual mode, which needs BOF3X_RA_DISC, the path of the
// player's USA PlayStation disc image, and BOF3X_RA_DIR, the folder that
// keeps the sign-in, and reads memory through ra_view.h; "both": the two side
// by side, each with its own set, account and pop-up;
// anything else is a Fatal) and, when on, starts the library and tells it
// whether a cheat is on. Cheats_Inject has run by then.
void Achievements_Start();

// The account mode, for the launcher's RetroAchievements sign-in boxes
// (docs/achievements-round.md C1a item 8): the exe host calls this before
// anything of the game is set up. -1 when BOF3X_RA_ACCOUNT is not set: the
// game starts as usual. Else the process's exit code: the mode ran and the
// host ends the process. BOF3X_RA_ACCOUNT is status, signin or signout, and
// BOF3X_RA_DIR names the folder that keeps the sign-in. signin reads the
// user name and the password as two lines of standard input, and nothing
// else carries them. One line goes to standard output: "signed-in <name>",
// "signed-out", "signed-out expired", or "failed <why>" (exit code 2).
int Achievements_Account();

// Once per game logic frame (the WinMain loop, after the tasks ran).
void Achievements_Frame();

// DIV-0255: whether the launcher's Protect ranked play box locks what would
// end ranked play (the options pages then change no cheat, and a quickload is
// refused); and the word that a cheat, or an extra that changes play, changed
// during play (one on ends the ranked run and makes the unlocks Casual).
bool Achievements_RankedLocked();
void Achievements_CheatChanged();

// TitleFlow_NewGameRecords, with the solo mode's stamp: the ranked mark (1
// when nothing that ends a ranked run is on, else 0), the run's frame count and
// the tag, all three ours in the save block's free tail (+0x1042..+0x104E).
void Achievements_NewGame();

// After Save_BuildBlock, before the file is written: a block that carries the
// ranked mark gets its keyed tag, and its checksum made again over it.
void Achievements_SaveBuilt(unsigned char* staging);

// A quicksave's save half, after its copy: the ranked mark leaves the copy
// (a save half loads like a quicksave, which is never ranked).
void Achievements_SaveHalfBuilt(unsigned char* half);

// A save slot was loaded into the block (LoadMenu_Read's good checksum).
void Achievements_SaveLoaded();

// A quicksave was restored (snapshot.cpp DoLoad's success): a save state, so
// the session's unlocks are Casual from here, and the block is a loaded one.
void Achievements_Quickloaded();

// Area_Enter's chapter advance: chapter `chapter` starts. Fires chapter_<n>.
void Achievements_ChapterStarts(unsigned chapter);

// A step nothing saves, from its own place in the code: `name` is an
// ACH_EVENT line of events.inc (anything else is a Fatal with achievements on).
void Achievements_Event(const char* name);

// GameMode5_Leave, on the way back to the field, before EventBattle_Id is
// cleared: `event_id` is the event fight's id (1..55, 0 for a random battle)
// and `end_flags` Battle_EndFlags (0x904AE8), whose bit 1 is the win. Fires
// fight_won_<id> for an event fight won.
void Achievements_BattleOver(unsigned event_id, unsigned end_flags);

// Event fight 27 (Beyd against Zig), from boss_25.cpp. Starts: Boss27_Setup.
// MemberActed: a party member took a turn that is not a Defend, whether the
// game's own test saw it or not (its test sleeps while script bit 3 is set).
// Enemy1Fell: Boss27_End with Zig down and the game's caught bit clear; fires
// fight_27_no_help when no MemberActed came since Starts. A quickload sets
// the mark: the mark is not in a snapshot, so the fight cannot be vouched for.
enum class Fight27 { Starts, MemberActed, Enemy1Fell };
void Achievements_Fight27(Fight27 what);

// The battle's round counter (0x904B90, 1 in the first round) was counted up
// to `round`, at a round's end (BattleTurnSteps' round step). Fires
// fight_22_round_10 when event fight 22's tenth round starts: the round the
// fight's enemy data has an AI row for (condition 0x14, EnemyAI_ChooseActions).
void Achievements_RoundCounted(unsigned round);

}  // namespace bof3
