// The raw addresses scena_calls.cpp reads or calls that symbols.toml does not
// name - each a load-bearing constant (CLAUDE.md rule 3). docs/scena_calls.md.
#pragma once

#include <cstdint>

#include "bof3/symbols.gen.h"

// Rebound 2026-09-28 (round ten's cleanup, docs/round-10-cleanup.md item 1):
// every constant here whose target is ours reads bof3::addr::<Name>. The values
// are unchanged - the fuzz keys on them - and the comments' "nobody owns" is as
// of the wave that wrote them.
namespace scena_calls::at {

// Callees nobody owns, called through the harness by address (SH_AT).
constexpr ::bof3::image::CodeVa kLeave{bof3::addr::Party_Remove};      // void(unsigned id): member `id` (its byte) leaves - Party_JoinReset, the id
                                                // taken out of both party lists 0x904065.. / 0x904062.. (the later ones
                                                // moved up, 0xFF behind), the field objects after it moved down one
                                                // (Party_Members, 0x14C each), Member_ClearState, Field_MemberCount - 1; nobody's
constexpr ::bof3::image::CodeVa kPalettes{bof3::addr::Party_ReloadPalettes};   // void(): per member below Field_MemberCount, Sprite_Current = the member
                                                // (Party_Members + 0x14C i), Sprite_ReleaseTint and Sprite_LoadPalette(0x80D380 +
                                                // 0x40 i, 0); nobody's (scena_se_callees.h kPartyPalettes)

// Data.
constexpr std::uint32_t kSaved = 0x903A10;      // u8[6]: a saved party - three member ids, then (0x903A13) a copy of the
                                                // second party list; written and read only by this block's entries
                                                // (after the pending area change 0x903A04..0x903A0F)
// kPartyLists: now Cond_Flags[0xd2] (symbols.toml). two 3-byte lists of member ids (field-event.md section 2), the second at +3
// kMemberIds: now Party_Members[0].char_id (symbols.toml). Party_Members + 0x89: a field member's character id (event-objs.md)
constexpr std::uint32_t kMemberStride = 0x14C;  // Party_Members's records
constexpr std::uint32_t kRecordStride = 0xA4;   // CharacterRecords' records: +9 a byte these set, +0xB bit 0 "in the party"
                                                // (Party_Join sets it; char-stats.md section 2 counts it)

}  // namespace scena_calls::at
