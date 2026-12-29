// World 3's areas 124..125, 127..128 and 130..134: the PSX's
// BIN/WORLD03/AREA124..134.EMI compiled into the exe at 0x41C890..0x41DAD0
// (Area_Descriptors entries 124..134; areas 126 and 129 name no code). Round
// ten, group AR3C: the band's 56 functions, none ours before, each read to its
// last instruction with capstone (2026-09-28) and taken through the area
// harness (area_harness.h). docs/area_w3c.md.
//
// Every one is a faithful replacement: no DIVERGENCE.md entry is owed. Reads
// by an unchecked index into the areas' .data tables are kept (they stay in
// .data); the band has no dispatch through a .data table of its own (its two
// jump tables are in .text, bounded). Every call goes through the harness
// (AH_CALL / AH_AT), so the start-up fuzz can stand recorders in for ours as
// for the originals' copies; the group's own callee (Area131_DisarmTail) is
// called the same way, so each function is fuzzed alone.
#include "hook/log.h"
#include "game/area_w3c.h"

#include <cstdint>
#include <cstring>

#include "bof3/symbols.gen.h"
#include "game/area_harness.h"
#include "game/area_w3c_callees.h"
#include "game/move_script_bytes.h"
#include "game/record_views.h"
#include "game/records.h"
#include "game/widescreen.h"
#include "hook/detour.h"

namespace {

namespace at = area_w3c::at;
using area_harness::Mem;
using move_script::Long;
using move_script::SetLong;
using move_script::SetWord;
using move_script::Word;
using U = std::uint32_t;

unsigned char& B(U address) { return *Mem(address); }
// The dword at `cell` as a pointer.
unsigned char* Ptr(U cell) { return Wide(unsigned char*, static_cast<U>(Long(Mem(cell)))); }
unsigned char* Focus() { return Ptr(::bof3::Img(AreaW1a_FocusObject_addr)); }

}  // namespace

// ===========================================================================
// Areas 124 and 125 (descriptors 0x6265C8, 0x626700; PSX 0x801F2DE0, 0x801F37F0)
// ===========================================================================

// ===========================================================================
// Area 127 (descriptor 0x626FE8; PSX 0x801F2D10)
// ===========================================================================

// ===========================================================================
// Area 128 (descriptor 0x627A88; PSX 0x801F3DA8)
// ===========================================================================

// ===========================================================================
// Area 130 (descriptor 0x628C80; PSX 0x801F500C)
// ===========================================================================

// ===========================================================================
// Area 131 (descriptor 0x629910; PSX 0x801F3CB8)
// ===========================================================================

// The talk scene the two choices open on the focus object: its +1 = 4, +0x84
// = 2, +0x83 = 4 / 2, word +0x8A = 0 (the focus pointer read again for each
// store after the first), with counter 0 = 0, MoveScript_Var7 7 and the step.
void FocusScene(unsigned char step, unsigned char b83) {
    unsigned char* const first = Focus();
    B(::bof3::Img(at::kCounter0.v)) = 0;
    B(::bof3::Img(MoveScript_Var7_addr)) = 7;
    B(::bof3::Img(MoveScript_PartyRecords_addr) + 0x65) = step;
    first[1] = 4;
    Focus()[0x84] = 2;
    Focus()[0x83] = b83;
    SetWord(Focus() + 0x8A, 0);
}

// ===========================================================================
// Area 132 (descriptor 0x62A598; PSX 0x801F4A44)
// ===========================================================================

// ===========================================================================
// Area 133 (descriptor 0x62B5C0; PSX 0x801F3DAC)
// ===========================================================================

// ===========================================================================
// Area 134 (descriptor 0x62C120; PSX 0x801F6374)
// ===========================================================================

void AreaW3c_Inject() {
    if (bof3::WantsShadow("area_w3c")) area_w3c::SelfTest();
}
