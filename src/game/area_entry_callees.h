// Internal to area_entry.cpp and area_entry_fuzz.cpp: the addresses the five
// functions touch that have no name in symbols.toml, and every call they make
// - through pointers, so that the start-up fuzz can stand recording functions
// in for them, for the originals' copies and for ours alike. Three callees
// are ours in this module (Party_SetUpMembers and Party_SwapMembers under
// Party_DropIn, Party_Members_SwapFields under Party_SwapMembers); through the
// pointers each function is still tested alone. docs/area-entry.md.
#pragma once

#include <cstdint>

#include "common/image_base.h"
#include "bof3/symbols.gen.h"

namespace area_entry {

// --- Addresses without a name --------------------------------------------
// The pending area change Field_ChangeArea writes (PSX 0x80143F10..1C;
// window_task_callees.h has the same four).
// kPendingArea: now AreaEntry_PendingArea (symbols.toml). u16
inline auto& kPendingX = SharedScratch.d_10;       // s32, 16.16
constexpr ::bof3::image::Va kPendingX_addr{SharedScratch_addr + 0x10}; // kPendingX's address, for the raw accessors that take one
// kPendingZ: now AreaEntry_PendingZ (symbols.toml). s32, 16.16
// kPendingFlags: now AreaEntry_PendingFlags (symbols.toml). u8
// Bits 4-6 of a link's flags byte: the PSX scratchpad's 0x1F800001, which
// the PC keeps at SharedScratch + 1. What reads it is not established.
inline auto& kLinkHigh = SharedScratch.b_01;
// Party_DropIn's three scratch lists, the PSX scratchpad's 0x1F800000,
// +4 and +8: per wanted position the record's +0x2C byte, per wanted
// position the record slot found, per record a copy of the party list that
// is struck out (0xFF) as records are taken. Four bytes apart, so a list of
// more than four overruns the next, as on the PSX.
constexpr ::bof3::image::Va kPickColumn{SharedScratch_addr};
constexpr ::bof3::image::Va kPickSlot{0x903854};
constexpr ::bof3::image::Va kPickFree{0x903858};
// The 3-byte party list (Party_Join's, move_cmds_callees.h kPartyLists).
// kPartyList: now Cond_Flags[0xd2] (symbols.toml).
// The eight 0xA4-byte character records Character_IndexById indexes by
// member (its values are 0..7), copied to a party record's +0x80 (PSX
// 0x80144964); symbols.toml line 84's save-record block.
// kCharacterRecords: now CharacterRecords (symbols.toml).
// The palettes Sprite_LoadPalette fills: 64 bytes per record's +5 byte
// (PSX 0x8002D600).
constexpr ::bof3::image::Va kPalettes{0x80D380};

// Party_Members's records (the party members' sprites) and the fields read here.
constexpr unsigned kRecord = 0x14C;
constexpr unsigned kRecColumn = 0x2C, kRecMember = 0x89, kRecPalette = 5;
constexpr unsigned kRecContext = 0x124, kRecScript = 0x130, kRecCharacter = 0x80, kRecCharacterIndex = 0x148;
constexpr unsigned kCharacterBytes = 0xA4;

struct Callees {
    unsigned char (__cdecl* flags_test)(const unsigned char*, unsigned);        // Flags_Test (ours)
    void (__cdecl* classify)();                                                 // Area_ClassifyPending (ours)
    void (__cdecl* pick_music)(unsigned, unsigned, unsigned);                   // Area_PickMusic (ours)
    void (__cdecl* kind2_place)(unsigned char);                                 // Kind2_Place (ours)
    void (__cdecl* member_clear)(unsigned);                                     // Member_ClearState (ours)
    void (__cdecl* context_reset)(unsigned char*);                              // ScriptContext_Reset (ours)
    void (__cdecl* load_palette)(unsigned short*, unsigned);                    // Sprite_LoadPalette (ours)
    void (__cdecl* member_sprite)(unsigned, unsigned);                          // Field_MemberSprite (ours)
    void (__cdecl* set_up)(unsigned, const unsigned char*);                     // Party_SetUpMembers (this module)
    void (__cdecl* swap_members)(unsigned, unsigned, unsigned);                 // Party_SwapMembers (this module)
    void (__cdecl* swap_fields)(unsigned, unsigned, unsigned);                  // Party_Members_SwapFields (this module)
};
extern const Callees kOriginals;
extern Callees g;

// BOF3X_SHADOW=area_entry: the start-up fuzz, area_entry_fuzz.cpp. Clones
// every original before AreaEntry_Inject patches it.
void SelfTest();

}  // namespace area_entry
