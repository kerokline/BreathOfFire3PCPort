// Cheats (docs/cheats.md): the EXP and zenny multipliers, DIV-0045, the
// steal roll that always passes, DIV-0046, every enemy's information
// shown, DIV-0187, the minigames that cannot be failed, DIV-0188, and the
// skill that is always learned, DIV-0226, and the faerie village's speed,
// DIV-0243, Zig one hit from falling, DIV-0267, and those of issue 404 below,
// DIV-0268 to DIV-0275. Each
// is a launcher setting carried by an environment variable, off when the
// variable is unset.
#pragma once

#include <cstdint>

#include "common/minigames.h"

// Reads BOF3X_EXP / BOF3X_ZENNY / BOF3X_STEAL / BOF3X_ENEMY_INFO /
// BOF3X_NO_FAIL / BOF3X_LEARN / BOF3X_FAERIE / BOF3X_ZIG / BOF3X_TIDE / BOF3X_ENGINE /
// BOF3X_NO_BATTLES / BOF3X_KEEP_ITEMS / BOF3X_MASTERS / BOF3X_KEEP_HP / BOF3X_KEEP_AP and patches the two steal rolls when asked. Called once from
// InjectAll.
void Cheats_Inject();

// DIV-0243: the faerie village's speed, BOF3X_FAERIE=n, 0..10, 1 when unset.
// The village counts battles (Game_BattleCount, 0x904134) from stamps it
// keeps of that count. With the speed n each battle since a stamp counts as n
// village battles; the count and the stamps stay in real battles, so the save
// is as it was (docs/cheats.md section 9). DIV-0245: unset, with the
// behaviour FasterFaerieVillage on (a mod's), 5.
std::uint32_t Cheats_FaerieSpeed();

// The village battles since `stamp`: (clock - stamp) x the speed, unsigned as
// the original's subtraction is. At 1 it is the original's difference.
std::uint32_t Cheats_FaerieElapsed(std::uint32_t clock, std::uint32_t stamp);

// The real battles that hold `span` village battles, rounded up: what a
// stamp moves by when the village spends `span`, and how far behind the
// clock a stamp is kept. At 1, and at 0 (where nothing is ever spent), `span`.
std::uint32_t Cheats_FaerieSpan(std::uint32_t span);

// A shop's level steps `q`, a quotient of the elapsed battles, with the level
// they are added to. The original adds them in a byte, so 256 steps add
// nothing; a speed above 1 brings that within a short absence, so there the
// steps stop at what the byte holds (the caller's cap then applies). At 0 and
// 1, `q` as it came.
std::uint32_t Cheats_FaerieSteps(std::uint32_t q, std::uint32_t level);

// DIV-0226: true under BOF3X_LEARN=1, and (DIV-0244) with the behaviour
// ExamineAlwaysLearns on (a mod's). Battle_MemberRollByAction
// (src/game/battle/dragon_cmd.cpp) then answers 1 whenever its other tests
// pass, whatever Rand gives: a member that watches an enemy learns the skill
// the enemy uses, if the skill can be learned, the party does not know it
// and the member's list has room. The coin flip for a skill that cannot be
// learned (Battle_MemberCoinFlip) is not touched. False when unset.
bool Cheats_LearnAlways();

// DIV-0188: true when BOF3X_NO_FAIL names the minigame (common/minigames.h;
// 1 names every one). A minigame's own code then skips
// the step that judges the player's attempt a failure, one site at a time
// as each is reached and verified (docs/cheats.md section 7): the rope pull
// (Area75_PhasePlay, src/game/area_w1f.cpp). Nothing else of a minigame
// changes - the player still plays it, they just cannot lose it. False when
// unset.
bool Cheats_MinigameNoFail(bof3x::Minigame minigame);
bool Cheats_AnyMinigameNoFail();

// DIV-0267: true under BOF3X_ZIG=1. BossZig_Enter (src/game/boss/boss_zig.cpp)
// then gives Zig 1 HP, attack, defense and agility in the duel with Beyd,
// event battle 0x1B.
bool Cheats_ZigOneHit();

// DIV-0268: true under BOF3X_TIDE=1. Area104_TideCountdown
// (src/game/area/area_104.cpp) then does not count down: the race against the
// tides has no time limit.
bool Cheats_TideNoLimit();

// DIV-0269: true under BOF3X_ENGINE=1. Area104_EngineStamina, the boat's in
// the race and on the open sea (area 121), then uses no stamina, so the
// engine never stalls.
bool Cheats_EngineNoStall();

// DIV-0270: true under BOF3X_NO_BATTLES=1. Field_EncounterDue
// (src/game/field/field_4.cpp), the one question both walks ask, then answers
// no: no random battle starts. A battle that a scene starts is not asked there.
bool Cheats_NoRandomBattles();

// DIV-0271: true under BOF3X_KEEP_ITEMS=1. An item used in battle
// (BattleItemCmd_Commit) or from the Items screen (FieldItems_UseOnMember) is
// not taken, and Battle_ReturnItem gives none back, as none was taken.
bool Cheats_ItemsKept();

// DIV-0272: true under BOF3X_MASTERS=1. MasterGrant_Step1Member
// (src/game/menu/master_quit.cpp) then asks for no levels gained.
bool Cheats_MastersTeachNow();

// DIV-0273: true under BOF3X_KEEP_HP=1, except in the two fights that the
// story has the party lose (event battles 0x0D and 0x16; the owner,
// 2026-12-22), where a party that cannot fall would never see the end. The
// party's members then lose no HP in battle; asked at each loss.
bool Cheats_HpKept();
bool Cheats_HpKeptAsked();   // the switch alone, whatever the fight

// DIV-0274: true under BOF3X_KEEP_AP=1. A party member's ability and the
// dragon genes cost 0 AP, and an enemy takes no AP.
bool Cheats_ApKept();

// A module's inject: `asked` (its cheat is on) needs the function at `address`
// ours. Not ours, Capcom's body would do as before and the cheat would do
// nothing: a Fatal that names the variable and the function.
void Cheats_Need(bool asked, std::uint32_t address, const char* variable, const char* function);

// DIV-0275, the triggered cheats: each does one thing when its key or pad
// input is pressed (input::FnAction::kCheatRefill, kCheatFish; none by
// default). Under a session that can make ranked runs they do nothing.
//
// Restores the party's HP and AP: in battle each member that has not fallen,
// in the field and the menu each member of the party with HP. False when there
// is no party to restore (src/game/menu/char.cpp).
bool Cheats_RefillParty();
// The fish on the line is asked for. The panel's pull (FishingPanel_S4Run)
// asks Cheats_FishAsked each frame and lands the fish; an ask no pull answers
// in kFishAskFrames logic frames is over.
void Cheats_FishAsk();
bool Cheats_FishAsked();
void Cheats_FishDone();
// Called by each of them when it is used; and whether one was used in this
// session, which makes it a cheated one for the achievements.
void Cheats_TriggerUsed(const char* what);
bool Cheats_AnyTriggerUsed();

// DIV-0187: true under BOF3X_ENEMY_INFO=1. Battle_SetupEnemy
// (src/game/battle_sprites.cpp) and Battle_PlaceBossActor
// (src/game/rest_3g.cpp) then give every enemy record's byte +0x8F the value
// 1 - the byte the original takes from the save's "kind defeated before" bit
// (Battle_EnemyKindFlag), 0 for a boss - so the HP gauge in the target and
// status banners and Identify's stats panel show for every enemy, bosses
// too. The bit set itself is not touched. False when unset.
bool Cheats_EnemyInfoShown();

// 1 unless BOF3X_EXP / BOF3X_ZENNY was set: what Battle_EnemyDefeated
// multiplies a fallen enemy's yield by before adding it to the battle total
// (0..10). The EXP one also scales the two boss hooks that write the EXP
// total themselves, Boss16_End and BossWeretigr_EndMove.
std::uint32_t Cheats_ExpMultiplier();
std::uint32_t Cheats_ZennyMultiplier();

// DIV-0046 on Pilfer's roll, which is ours since round eight (Steal_Start,
// src/game/magic_fx_reached.cpp): the mask the random byte takes - 0xFF, or
// 0 when the cheat's patch is in Capcom's body at 0x4B5691 (BOF3X_STEAL=1 and
// not BOF3X_ORIGINAL=Cheat_StealAlways). Read from those bytes after the
// patch, so ours rolls exactly as the patched original would.
std::uint32_t Cheats_PilferRollMask();

// The same for Steal's roll, ours since round nine (SkillSteal_Roll,
// src/game/magic_steal.cpp): the byte at 0x4F51EF after the patch.
std::uint32_t Cheats_StealRollMask();

// DIV-0258, the options pages in the game (src/game/config_pages.h): a cheat
// changed during play. Until then every value above is the one Cheats_Inject
// read at the start.
enum class Cheat : std::uint8_t { Exp, Zenny, Faerie, Steal, Learn, EnemyInfo, kCount };

// What the cheat holds now: a multiplier 0..10, or 0 / 1.
std::uint32_t Cheats_Value(Cheat cheat);

// Null when the pages may change the cheat; else why not, for the log: a
// function that the cheat lives in is not ours in this start (each module's
// inject says so through Cheats_Forbid), the hosted build for the steal rolls
// (their patch is in Capcom's code there), or a mod's behaviour that holds the
// switch on (DIV-0244).
const char* Cheats_Refused(Cheat cheat);

// A module's inject, for a function of its cheat that is not ours: the pages
// then leave the cheat alone. `why` is a string literal.
void Cheats_Forbid(Cheat cheat, const char* why);

// True when FasterFaerieVillage (DIV-0245) is on: the village's speed 1 then
// means the mod's speed, as the launcher's slider at 1 does, so the pages do
// not offer 1.
bool Cheats_FaerieModOn();

// Sets the cheat (a multiplier 0..10, or 0 / 1) and logs the change. A Fatal
// when Cheats_Refused(cheat) is not null, or on a value out of range.
void Cheats_Set(Cheat cheat, std::uint32_t value);
