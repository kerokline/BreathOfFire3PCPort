// Group R1D's raw addresses (round fourteen, wave one; docs/rest_1d.md): the
// .data state tables its 27 dispatchers jump through, each named as a [[data]]
// entry in symbols.toml with the count its own reader reaches (section 3 of the
// doc), and the cells the group's code names by address. Every function the
// group calls is ours already (R0A's helpers, the field engine's), so no
// callee is listed by address: the tables' entries are other groups' and the
// group's own handlers, reached by what the table holds.
#pragma once

#include <cstdint>

namespace rest_1d {
namespace at {

// The state tables, in address order. "by +2" / "by +3": Sprite_Current's
// state byte the reader indexes with; "by +0x2C": its u16 member word.
// kAction9Member1State1Steps: now PartyAction9_Member1State1Steps (symbols.toml). 3, by +3   (PartyAction9_Member1State1)
// kIdleAction9Member2States: now PartyIdleAction9_Member2States (symbols.toml). 3, by +2   (PartyIdleAction9_Member2)
// kAction9Member2States: now PartyAction9_Member2States (symbols.toml). 3, by +2   (PartyAction9_Member2)
// kIdleAction9Members: now PartyIdleAction9_Members (symbols.toml). 3, by +0x2C (PartyIdleAction9_ByMember)
// kAction9Members: now PartyAction9_Members (symbols.toml). 3, by +0x2C (PartyAction9_ByMember)
// kIdleAction10Member0States: now PartyIdleAction10_Member0States (symbols.toml). 3, by +2   (PartyIdleAction10_Member0)
// kAction10Member0States: now PartyAction10_Member0States (symbols.toml). 2, by +2   (PartyAction10_Member0)
// kIdleAction10Member1States: now PartyIdleAction10_Member1States (symbols.toml). 3, by +2   (PartyIdleAction10_Member1)
// kAction10Member1States: now PartyAction10_Member1States (symbols.toml). 3, by +2   (PartyAction10_Member1)
// kIdleAction10Member2States: now PartyIdleAction10_Member2States (symbols.toml). 3, by +2   (PartyIdleAction10_Member2)
// kAction10Member2States: now PartyAction10_Member2States (symbols.toml). 2, by +2   (PartyAction10_Member2)
// kIdleAction10Members: now PartyIdleAction10_Members (symbols.toml). 3, by +0x2C (PartyIdleAction10_ByMember)
// kAction10Members: now PartyAction10_Members (symbols.toml). 3, by +0x2C (PartyAction10_ByMember)
// kIdleAction11Member0States: now PartyIdleAction11_Member0States (symbols.toml). 3, by +2   (PartyIdleAction11_Member0)
// kAction11Member0States: now PartyAction11_Member0States (symbols.toml). 2, by +2   (PartyAction11_Member0)
// kIdleAction11Member1States: now PartyIdleAction11_Member1States (symbols.toml). 3, by +2   (PartyIdleAction11_Member1)
// kAction11Member1States: now PartyAction11_Member1States (symbols.toml). 3, by +2   (PartyAction11_Member1)
// kIdleAction11Members: now PartyIdleAction11_Members (symbols.toml). 3, by +0x2C (PartyIdleAction11_ByMember)
// kAction11Members: now PartyAction11_Members (symbols.toml). 3, by +0x2C (PartyAction11_ByMember)
// kIdleAction12Member0States: now PartyIdleAction12_Member0States (symbols.toml). 3, by +2   (PartyIdleAction12_Member0)
// kAction12Member0States: now PartyAction12_Member0States (symbols.toml). 2, by +2   (PartyAction12_Member0)
// kAction12Member0State0Steps: now PartyAction12_Member0State0Steps (symbols.toml). 5, by +3   (PartyAction12_Member0State0)
// kAction12Member0State1Steps: now PartyAction12_Member0State1Steps (symbols.toml). 3, by +3   (PartyAction12_Member0State1)
// kIdleAction12Member1States: now PartyIdleAction12_Member1States (symbols.toml). 3, by +2   (PartyIdleAction12_Member1)
// kIdleAction12Members: now PartyIdleAction12_Members (symbols.toml). 3, by +0x2C (PartyIdleAction12_ByMember)
// kAction12Members: now PartyAction12_Members (symbols.toml). 3, by +0x2C (PartyAction12_ByMember)
// kIdleAction13Member0States: now PartyIdleAction13_Member0States (symbols.toml). 3, by +2   (PartyIdleAction13_Member0)

// Cells the group's code names by address.
// kSteps: now Field_DirectionSteps (symbols.toml). Field_DirectionSteps: 8 rows of two longs (x, z)
// kSpriteFlag: now Sprite_Objects[0].context (symbols.toml). Sprite_Objects + 0x80, by 0xA4 a record
// kExtraFlag: now Sprite_ObjectsExtra[0].context (symbols.toml). Sprite_ObjectsExtra + 0x80, by 0xA4 a record
constexpr ::bof3::image::Va kScriptFlagsHi{0x9039A3};  // Field_ScriptFlags' high byte (bit 0x10: the word's 0x1000)

}  // namespace at
}  // namespace rest_1d
