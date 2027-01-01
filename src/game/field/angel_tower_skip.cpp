#include "game/field/angel_tower_skip.h"

#include <cstdint>

#include "bof3/symbols.gen.h"
#include "game/inventory_ops_callees.h"
#include "game/move_script_bytes.h"
#include "hook/detour.h"
#include "hook/log.h"

namespace {
std::uint8_t g_on = 0;   // 1 through PatchBytes("AngelTowerSkip") in AngelTowerSkip_Inject
}  // namespace

void AngelTowerSkip_Inject() {
    const std::uint8_t was = 0, is = 1;
    bof3::PatchBytes("AngelTowerSkip", &g_on, &was, &is, 1);
    bof3::Log("DIV-0278    a fight in area 83 opens the corridor behind the ledge to fights (on unless the line above says OFF)");
}

// DIV-0278 AngelTowerSkip. On the US and European PlayStation discs the
// decompressor keeps its state at a fixed address, 0x800327A0 (US 0x80164028),
// and the area's placement map is loaded at 0x80032000, 5,000 bytes: the state
// lies over the map's rows 48 to 50. Area 83's corridor behind the ledge is
// row 49, a zero nibble end to end, so no fight can be placed there - until a
// fight anywhere in the area has run the decompressor. The door from the room
// before stays in area 83, so the map is not loaded again (Area_Enter), here as
// there. The PC has no such decompressor (docs/type1-compression.md 1) and
// keeps the map in an array of its own, so the state is written here.
//
// The words are what one fight left on the US disc after an escape: addresses
// of that program and its counters, none of them from the game's files. The
// corridor's are +0x20, the same in every dump, and +0x24, a count seen from 1
// to 4. +0x00 follows the last thing unpacked and lies on row 48, outside the
// corridor. The map's nibbles say who can stand where as well as whether a
// fight can start, so another value would place the party elsewhere than the
// PlayStation does.
void AngelTowerSkip_BattleOver() {
    if (!g_on) return;
    constexpr unsigned kArea = 83;
    if (Game_AreaNumber != kArea) return;
    constexpr std::uint32_t kAt = 0x800327A0 - 0x80032000;
    constexpr std::uint32_t kState[16] = {
        0x80093332,   // +0x00 where the last packed data ended
        0,
        0x1F800000,   // +0x08 the scratchpad
        0,
        0,
        2,            // +0x14
        0x1F800400,   // +0x18 the scratchpad's end
        0x8016432C,   // +0x1C the copy loop
        0x80146488,   // +0x20 s0: the loader's record
        3,            // +0x24 s1
        0, 0, 0, 0, 0, 0,   // +0x28 s2..s7
    };
    for (unsigned i = 0; i < 16; ++i)
        move_script::SetLong(move_script::At(::bof3::Img(inventory_ops::at::kCellMap.v) + kAt + 4 * i),
                             static_cast<std::int32_t>(kState[i]));
    bof3::Log("DIV-0278    AngelTowerSkip: a fight in area %u is over, the corridor behind the ledge takes fights", kArea);
}
