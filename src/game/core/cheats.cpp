#include "game/cheats.h"


#include <cstdint>
#include <cstdlib>

#include "bof3/symbols.gen.h"
#include "common/strto32.h"
#include "game/achievements/achievements.h"
#include "hook/behaviour.h"
#include "hook/code_bytes.h"
#include "hook/detour.h"
#include "hook/host.h"
#include "hook/log.h"
#include "os/env.h"

// Cheats: the same three the archival sibling offers as mods (its
// docs/EXP_BOOST.md and docs/STEAL.md) as launcher settings here, and two
// of our own: every enemy's information shown (DIV-0187) and the minigames
// that cannot be failed (DIV-0188).
//
// DIV-0045: BOF3X_EXP=n / BOF3X_ZENNY=n, 0..10 (more is clamped to 10, with
// a log line, so that an older bof3x.ini's 50 still starts the game).
// Battle_EnemyDefeated (src/game/battle_flow.cpp, ours) multiplies the fallen
// enemy's yield by this before adding it to the battle total, so the results
// screen, the per-member split and any level-ups follow, and the enemy's own
// record is left as it was. Two boss hooks write the EXP total themselves
// and take the EXP multiplier too: Boss16_End (0x43A190, Balio and Sunder's
// second fight, src/game/boss_sc.cpp), which sets the total to the two
// enemies' own +0x96 on a win, and BossWeretigr_EndMove (0x43D5A0,
// src/game/boss_sa.cpp), which adds Weretigr's. 1 is the original's; 0
// grants nothing.
//
// DIV-0046: BOF3X_STEAL=1. Pilfer and Steal each run from a copy of one
// routine (the PSX's MAGIC065.EMI and MAGIC216.EMI, one function each in the
// exe: the state step at 0x4B54F0 for Pilfer, 0x4F5140 for Steal). Both roll
//
//     Rand() & 0xFF  <  rate[enemy +0x1A] * agility tier
//
// with Steal_RateTable (0x65AC20 / 0x65C204, eight rates, the PSX's byte for
// byte; read in place, never copied - docs/exe-table-audit.md) and the tier 12 .. 4 by the attacker's agility less
// the enemy's. The random byte's mask, `and eax, 0xFF` at 0x4B5690 and
// 0x4F51EE, becomes `and eax, 0` - the sibling's patch - so the roll passes
// whenever the enemy's chance was above zero. An enemy at steal level 0
// stays unstealable, an enemy with nothing still says so, and the routine
// clears the item on success, so the first attempt takes it and there is no
// farming.
//
// Since round eight Pilfer's step 0x4B54F0 is ours (Steal_Start in
// src/game/magic_fx_reached.cpp) and never runs Capcom's patched body, so it
// asks Cheats_PilferRollMask for the mask: the byte this patch leaves at
// 0x4B5691, read back after it. The patch is still made, so that
// BOF3X_ORIGINAL=Steal_Start keeps the cheat, and the shadow fuzz's copy of
// the original carries it. Since round nine Steal's step 0x4F5140 is ours
// too (SkillSteal_Roll in src/game/magic_steal.cpp) and reads its mask the
// same way, from 0x4F51EF (Cheats_StealRollMask).
//
// DIV-0187: BOF3X_ENEMY_INFO=1. An enemy's HP gauge and Identify's stats
// panel read the enemy record's byte +0x8F, which Battle_SetupEnemy
// (0x494320, ours) copies from the save's per-kind bit set at 0x904068
// (Battle_EnemyKindFlag 0x494EA0; the bit is set by Battle_EnemyDefeated
// 0x437470, so it reads "a kind the party has beaten before") and which
// Battle_PlaceBossActor (0x494570, ours) clears for a boss. With the cheat
// on, both write 1 instead, so every enemy shows its gauge and its stats
// from the first meeting, bosses included. The bit set, and so the save, is
// left as it was: the cheat off, the game is where it would have been.
//
// DIV-0188: BOF3X_NO_FAIL=<minigames> (common/minigames.h; 1 is every
// one). Each minigame is a state of its own
// subsystem (an area's field tail kind, an effect kind, a scenario step:
// docs/button-tests.md 2.2), and each judges the player's attempt in a
// step of its own, so the switch is one bit each here and one guarded branch
// per minigame, added as each is reached by a recorded route and verified.
// The rope pull (area 75): Area75_PhasePlay sends the pull to its missed
// phase on more than three presses out of turn, more than 0x1E idle frames
// or the two counters more than 0xC8 apart; with the switch on it never
// does, and the pull runs until the player's counter reaches the mark.
// The module that owns a guarded function checks at inject that the
// function is ours when the switch is on (AreaW1f_Inject): Capcom's body
// would judge as before and the cheat would be silently half off.
//
// DIV-0226: BOF3X_LEARN=1. A party member that watches an enemy (Examine:
// the member's +0x130 bit 0, its +0x124 the enemy) is picked by
// Battle_PickFlag8Member when a test passes. For a skill that can be learned
// (the action record's u16 +4 bit 0x200) the test is
// Battle_MemberRollByAction (0x453910), 1 in the odds of the skill's class
// (0x64F0FC / 0x64F104); with the cheat on it answers 1 once its other tests
// pass - the member in the fight and watching the actor, the skill not known
// yet, room in the member's list. Rand is still called once, as before, so
// the random stream is where it would have been. For a skill that cannot be
// learned the test is Battle_MemberCoinFlip (0x453A10), whose pick ends in
// the "cannot be learned" message (system message 0x23): the cheat leaves
// it alone.
//
// DIV-0243: BOF3X_FAERIE=n, 0..10, the faerie village's speed. Every step of
// the village (areas 175..185, src/game/community/) is a number of battles
// since a stamp of Game_BattleCount: the code asks Cheats_FaerieElapsed for
// that number, which is the difference times n. The one count that is not a
// difference, the clearing and building count Field_AfterBattleTally adds one
// to after a battle, adds n. The stamps a battle pushes up by one while a
// room has no faerie (Records_CountUnpaired, _OfKind) are left alone: one
// real battle a battle keeps the difference still at any speed. 1 is the
// original's; 0 stops the village. docs/cheats.md section 9 has each site.
//
// DIV-0267: BOF3X_ZIG=1. BossZig_Enter gives Zig 1 HP, attack, defense and agility in event
// battle 0x1B, the duel, so that the first hit of Beyd's that lands ends it.
//
// DIV-0268: BOF3X_TIDE=1, the race against the tides has no time limit; and
// DIV-0269: BOF3X_ENGINE=1, the boat's engine never overheats. Both are in
// src/game/area/area_104.cpp.
//
// DIV-0270 to DIV-0274, the rest of issue 404: BOF3X_NO_BATTLES=1, no random
// battle; BOF3X_KEEP_ITEMS=1, a used item is not taken; BOF3X_MASTERS=1, a
// master asks for no levels; BOF3X_KEEP_HP=1 and BOF3X_KEEP_AP=1, the party
// loses no HP in battle and its abilities cost no AP. DIV-0275: the triggered
// cheats, a key or a pad input each. docs/cheats.md sections 12 to 16.
//
// Every harness run leaves these unset: with the variables unset nothing
// here changes a byte or a number, and the battle_flow fuzz compares ours
// against the original with the multipliers at 1.

namespace {

std::uint32_t g_exp = 1, g_zenny = 1;
bool g_enemy_info = false;
unsigned g_no_fail = 0;   // MinigameBit of each minigame that cannot be failed
bool g_zig = false;
bool g_tide = false;
bool g_engine = false;
bool g_no_battles = false, g_keep_items = false, g_masters = false, g_keep_hp = false, g_keep_ap = false;
bool g_trigger_used = false;
bool g_fish_asked = false;
std::uint32_t g_fish_asked_at = 0;           // Frame_Counter at the ask
constexpr std::uint32_t kFishAskFrames = 60;   // two seconds: a press just before the pull begins still counts
bool g_learn = false;
std::uint32_t g_faerie = 1;
bool g_learn_mod = false;    // DIV-0244's behaviour holds the learn switch on (Cheats_Refused)
bool g_faerie_mod = false;   // DIV-0245's behaviour is on (Cheats_FaerieModOn)
bool g_steal_off = false;    // the code name Cheat_StealAlways is turned off: asked once, at the start (the
                             // question reads the list into 8 KB of stack, too much for a call during play)
// The roll masks: the imm32 at kPilferMaskImm / kStealMaskImm in this build -
// 0xFF, or 0 once DIV-0046's patch goes in. Values of ours, never read from
// the code (docs/operand-store.md); hosted, Operands_Check compares them.
std::uint32_t g_pilfer_mask = 0xFF;
std::uint32_t g_steal_mask = 0xFF;

constexpr std::int32_t kMultiplierMax = 10;   // the owner, 2026-10-02: 50 was humorously large
constexpr std::uint32_t kModFaerieSpeed = 5;  // DIV-0245, the owner, 2026-11-21: the Definitive Edition's speed

// 0..10, 1 when unset. A number above 10 is clamped to 10 and logged (an ini
// saved while the cap was 50 must not lock its owner out); anything that is
// not a whole number 0 or more is a Fatal, as a wrong BOF3X_FILTER is.
std::uint32_t Multiplier(const char* var) {
    char text[16];
    const std::uint32_t n = bof3::os::GetEnv(var, text, sizeof text);
    if (n == 0) return 1;
    char* end = nullptr;
    const std::int32_t v = n < sizeof text ? bof3::StrToL32(text, &end, 10) : -1;
    if (end == nullptr || end == text || *end != '\0' || v < 0) bof3::Fatal("%s must be 0..%d", var, kMultiplierMax);
    if (v > kMultiplierMax) {
        bof3::Log("DIV-0045    %s=%d is above the cap, %d used", var, v, kMultiplierMax);
        return static_cast<std::uint32_t>(kMultiplierMax);
    }
    return static_cast<std::uint32_t>(v);
}

// 0 or 1, false when unset; anything else is a Fatal, as a wrong
// BOF3X_FILTER is.
bool Flag(const char* var) {
    char text[8];
    const std::uint32_t n = bof3::os::GetEnv(var, text, sizeof text);
    if (n == 0) return false;
    if (n >= sizeof text || (text[0] != '0' && text[0] != '1') || text[1] != '\0') bof3::Fatal("%s must be 0 or 1", var);
    return text[0] == '1';
}

// The minigames BOF3X_NO_FAIL names, none when unset; anything else is a Fatal.
unsigned Minigames(const char* var) {
    char text[64];
    const std::uint32_t n = bof3::os::GetEnv(var, text, sizeof text);
    if (n == 0) return 0;
    unsigned mask = 0;
    if (n >= sizeof text || !bof3x::MinigamesParse(text, &mask))
        bof3::Fatal("%s must be 0, 1 (every minigame), or a list of rope, valve, chop, well, shisu with commas", var);
    return mask;
}

// The mask's immediate with the compare after it, so that a wrong address
// cannot pass for the right one: `25 FF 00 00 00 / 3B C7` (Pilfer, cmp eax,
// edi) and `25 FF 00 00 00 / 3B C6` (Steal, cmp eax, esi).
constexpr std::uint32_t kPilferMaskImm = 0x4B5691;
constexpr std::uint32_t kStealMaskImm = 0x4F51EF;

}  // namespace

void Cheats_Inject() {
    g_exp = Multiplier("BOF3X_EXP");
    g_zenny = Multiplier("BOF3X_ZENNY");
    if (g_exp != 1 || g_zenny != 1) bof3::Log("DIV-0045    EXP x%u, zenny x%u (BOF3X_EXP, BOF3X_ZENNY)", (std::uint32_t)g_exp, (std::uint32_t)g_zenny);

    g_enemy_info = Flag("BOF3X_ENEMY_INFO");
    if (g_enemy_info) bof3::Log("DIV-0187    every enemy shows its HP gauge and its Identify stats, bosses too (BOF3X_ENEMY_INFO)");

    g_no_fail = Minigames("BOF3X_NO_FAIL");
    for (unsigned i = 0; i < bof3x::kMinigameCount; ++i)
        if (g_no_fail & (1u << i)) bof3::Log("DIV-0188    the minigame cannot be failed: %s (BOF3X_NO_FAIL)", bof3x::kMinigameWords[i]);

    g_zig = Flag("BOF3X_ZIG");
    if (g_zig) bof3::Log("DIV-0267    Zig has 1 HP, attack, defense and agility in the duel with Beyd (BOF3X_ZIG)");

    g_tide = Flag("BOF3X_TIDE");
    if (g_tide) bof3::Log("DIV-0268    the race against the tides has no time limit (BOF3X_TIDE)");

    g_engine = Flag("BOF3X_ENGINE");
    if (g_engine) bof3::Log("DIV-0269    the boat's engine never overheats (BOF3X_ENGINE)");

    g_no_battles = Flag("BOF3X_NO_BATTLES");
    if (g_no_battles) bof3::Log("DIV-0270    no random battles (BOF3X_NO_BATTLES)");
    g_keep_items = Flag("BOF3X_KEEP_ITEMS");
    if (g_keep_items) bof3::Log("DIV-0271    a used item is not taken (BOF3X_KEEP_ITEMS)");
    g_masters = Flag("BOF3X_MASTERS");
    if (g_masters) bof3::Log("DIV-0272    a master teaches with no levels gained (BOF3X_MASTERS)");
    g_keep_hp = Flag("BOF3X_KEEP_HP");
    if (g_keep_hp) bof3::Log("DIV-0273    the party loses no HP in battle, except in fights 13 and 22 (BOF3X_KEEP_HP)");
    g_keep_ap = Flag("BOF3X_KEEP_AP");
    if (g_keep_ap) bof3::Log("DIV-0274    the party's abilities cost no AP (BOF3X_KEEP_AP)");

    // DIV-0244: a mod's behaviour ExamineAlwaysLearns turns the same switch on.
    const bool learn_env = Flag("BOF3X_LEARN");
    g_learn = learn_env || bof3::BehaviourOn(bof3::behaviours::Id::ExamineAlwaysLearns);
    g_learn_mod = bof3::BehaviourOn(bof3::behaviours::Id::ExamineAlwaysLearns);
    g_steal_off = bof3::CodeNameOff("Cheat_StealAlways") != nullptr;
    if (g_learn)
        bof3::Log("DIV-0226    a member that watches an enemy always learns its skill (%s)",
                  learn_env ? "BOF3X_LEARN" : "DIV-0244, the behavior ExamineAlwaysLearns");

    // DIV-0245: a mod's behaviour FasterFaerieVillage gives the speed
    // kModFaerieSpeed when BOF3X_FAERIE is unset. The launcher sends the
    // variable only when the slider is not 1, so the slider at 1 leaves the
    // speed to the mod and any other number is the player's.
    char faerie_text[4];
    const bool faerie_env = bof3::os::GetEnv("BOF3X_FAERIE", faerie_text, sizeof faerie_text) != 0;
    g_faerie = Multiplier("BOF3X_FAERIE");
    const bool faerie_mod = !faerie_env && bof3::BehaviourOn(bof3::behaviours::Id::FasterFaerieVillage);
    if (faerie_mod) g_faerie = kModFaerieSpeed;
    g_faerie_mod = bof3::BehaviourOn(bof3::behaviours::Id::FasterFaerieVillage);
    if (g_faerie != 1)
        bof3::Log("DIV-0243    the faerie village counts each battle %u times (%s)", (std::uint32_t)g_faerie,
                  faerie_mod ? "DIV-0245, the behavior FasterFaerieVillage" : "BOF3X_FAERIE");

    bof3::Operand("DIV-0046 Pilfer roll mask", kPilferMaskImm, &g_pilfer_mask, 4);
    bof3::Operand("DIV-0046 Steal roll mask", kStealMaskImm, &g_steal_mask, 4);
    if (!Flag("BOF3X_STEAL")) return;
    const std::uint8_t pilfer_was[] = {0xFF, 0x00, 0x00, 0x00, 0x3B, 0xC7}, pilfer_is[] = {0x00, 0x00, 0x00, 0x00, 0x3B, 0xC7};
    const std::uint8_t steal_was[] = {0xFF, 0x00, 0x00, 0x00, 0x3B, 0xC6}, steal_is[] = {0x00, 0x00, 0x00, 0x00, 0x3B, 0xC6};
    if (bof3::PatchBytes("Cheat_StealAlways", kPilferMaskImm, pilfer_was, pilfer_is, 6)) g_pilfer_mask = 0;
    if (bof3::PatchBytes("Cheat_StealAlways", kStealMaskImm, steal_was, steal_is, 6)) g_steal_mask = 0;
    bof3::Log("DIV-0046    steal always succeeds (BOF3X_STEAL)");
}

std::uint32_t Cheats_ExpMultiplier() { return g_exp; }
std::uint32_t Cheats_ZennyMultiplier() { return g_zenny; }
std::uint32_t Cheats_PilferRollMask() { return g_pilfer_mask; }
std::uint32_t Cheats_StealRollMask() { return g_steal_mask; }
bool Cheats_EnemyInfoShown() { return g_enemy_info; }
bool Cheats_MinigameNoFail(bof3x::Minigame minigame) { return (g_no_fail & bof3x::MinigameBit(minigame)) != 0; }
bool Cheats_AnyMinigameNoFail() { return g_no_fail != 0; }
bool Cheats_ZigOneHit() { return g_zig; }
bool Cheats_TideNoLimit() { return g_tide; }
bool Cheats_EngineNoStall() { return g_engine; }
bool Cheats_LearnAlways() { return g_learn; }
bool Cheats_NoRandomBattles() { return g_no_battles; }
bool Cheats_ItemsKept() { return g_keep_items; }
bool Cheats_MastersTeachNow() { return g_masters; }
bool Cheats_HpKeptAsked() { return g_keep_hp; }
bool Cheats_ApKept() { return g_keep_ap; }

bool Cheats_HpKept() {
    if (!g_keep_hp) return false;
    // The owner, 2026-12-22 and before (solo_battle.cpp kFightRules): the first
    // Balio and Sunder fight and chapter 5's Garr fight are lost by the story.
    const unsigned char fight = EventBattle_Id;
    return fight != 0x0D && fight != 0x16;
}

void Cheats_Need(bool asked, std::uint32_t address, const char* variable, const char* function) {
    if (asked && !bof3::IsEnabled(address)) bof3::Fatal("%s=1 needs %s ours, and it is disabled", variable, function);
}

void Cheats_FishAsk() {
    g_fish_asked = true;
    g_fish_asked_at = Frame_Counter;
}

bool Cheats_FishAsked() {
    if (g_fish_asked && Frame_Counter - g_fish_asked_at > kFishAskFrames) g_fish_asked = false;
    return g_fish_asked;
}

void Cheats_FishDone() { g_fish_asked = false; }

void Cheats_TriggerUsed(const char* what) {
    bof3::Log("DIV-0275    %s", what);
    if (g_trigger_used) return;
    g_trigger_used = true;
    bof3::Achievements_CheatChanged();
}

bool Cheats_AnyTriggerUsed() { return g_trigger_used; }

std::uint32_t Cheats_FaerieSpeed() { return g_faerie; }

std::uint32_t Cheats_FaerieElapsed(std::uint32_t clock, std::uint32_t stamp) { return (clock - stamp) * g_faerie; }

std::uint32_t Cheats_FaerieSpan(std::uint32_t span) {
    if (g_faerie <= 1) return span;
    return (span + g_faerie - 1) / g_faerie;
}

std::uint32_t Cheats_FaerieSteps(std::uint32_t q, std::uint32_t level) {
    if (g_faerie <= 1) return q;
    const std::uint32_t room = level < 0xFF ? 0xFFu - level : 0u;
    return q < room ? q : room;
}

// --- DIV-0258: a cheat changed during play (src/game/config_pages.h) --------

namespace {

const char* g_forbidden[static_cast<unsigned>(Cheat::kCount)] = {};

}  // namespace

void Cheats_Forbid(Cheat cheat, const char* why) {
    const auto i = static_cast<unsigned>(cheat);
    if (i >= static_cast<unsigned>(Cheat::kCount)) bof3::Fatal("Cheats_Forbid: cheat %u", i);
    if (g_forbidden[i] == nullptr) g_forbidden[i] = why;
}

bool Cheats_FaerieModOn() { return g_faerie_mod; }

std::uint32_t Cheats_Value(Cheat cheat) {
    switch (cheat) {
    case Cheat::Exp: return g_exp;
    case Cheat::Zenny: return g_zenny;
    case Cheat::Faerie: return g_faerie;
    case Cheat::Steal: return (g_pilfer_mask == 0 && g_steal_mask == 0) ? 1u : 0u;
    case Cheat::Learn: return g_learn ? 1u : 0u;
    case Cheat::EnemyInfo: return g_enemy_info ? 1u : 0u;
    default: bof3::Fatal("Cheats_Value: cheat %u", static_cast<unsigned>(cheat));
    }
}

const char* Cheats_Refused(Cheat cheat) {
    const auto i = static_cast<unsigned>(cheat);
    if (i >= static_cast<unsigned>(Cheat::kCount)) bof3::Fatal("Cheats_Refused: cheat %u", i);
    if (g_forbidden[i] != nullptr) return g_forbidden[i];
    if (cheat == Cheat::Learn && g_learn_mod) return "a mod's behavior ExamineAlwaysLearns holds it on";
    if (cheat == Cheat::Steal) {
        // Hosted, the cheat is six bytes in each of Capcom's two rolls, written
        // once at the start; here the two masks are values of ours.
        if (!bof3::IsExeHost()) return "the hosted build patches Capcom's steal rolls at the start";
        if (g_steal_off) return "Cheat_StealAlways is turned off (BOF3X_OFF)";
    }
    return nullptr;
}

void Cheats_Set(Cheat cheat, std::uint32_t value) {
    if (const char* why = Cheats_Refused(cheat)) bof3::Fatal("Cheats_Set: cheat %u cannot change: %s", static_cast<unsigned>(cheat), why);
    const bool multiplier = cheat == Cheat::Exp || cheat == Cheat::Zenny || cheat == Cheat::Faerie;
    if (value > (multiplier ? static_cast<std::uint32_t>(kMultiplierMax) : 1u))
        bof3::Fatal("Cheats_Set: cheat %u to %u", static_cast<unsigned>(cheat), value);
    switch (cheat) {
    case Cheat::Exp:
        g_exp = value;
        bof3::Log("DIV-0045    EXP x%u (the options pages, DIV-0258)", value);
        break;
    case Cheat::Zenny:
        g_zenny = value;
        bof3::Log("DIV-0045    zenny x%u (the options pages, DIV-0258)", value);
        break;
    case Cheat::Faerie:
        g_faerie = value;
        bof3::Log("DIV-0243    the faerie village counts each battle %u times (the options pages, DIV-0258)", value);
        break;
    case Cheat::Steal:
        g_pilfer_mask = g_steal_mask = value ? 0u : 0xFFu;
        bof3::Log("DIV-0046    steal %s (the options pages, DIV-0258)", value ? "always succeeds" : "rolls as the original");
        break;
    case Cheat::Learn:
        g_learn = value != 0;
        bof3::Log("DIV-0226    a member that watches an enemy %s (the options pages, DIV-0258)",
                  value ? "always learns its skill" : "rolls for its skill as the original");
        break;
    case Cheat::EnemyInfo:
        g_enemy_info = value != 0;
        bof3::Log("DIV-0187    every enemy's HP gauge and Identify stats: %s (the options pages, DIV-0258)", value ? "shown" : "as the original");
        break;
    default: bof3::Fatal("Cheats_Set: cheat %u", static_cast<unsigned>(cheat));
    }
}
