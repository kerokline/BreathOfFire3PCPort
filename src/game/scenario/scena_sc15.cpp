// Scenario chapters 15..19 (the PSX's SCENA15..SCENA19.EMI), compiled into the
// exe at 0x567DC0..0x56B2A0 with 0x537580 (chapter 15), 0x56C080 (chapter 16's
// object hook, the one of its slots the title-states work left) and
// 0x56C130..0x56D5E0 (chapters 17, 18 and 19). docs/scena_sc15.md.
//
//   - Chapter 15, vtable Scena15_Hooks: the frame jumps through Scena15_States
//     on the s8 0x8034E2 (0 is chapter 13/14's 0x5646B0, state 1; 1
//     Scena15_EnterArea, the set-up of the area entered, state 2; 2
//     Scena15_Run, which jumps through Scena15_Runs on MoveScript_Var7 to six
//     runs). Each run is a step machine on the u8 0x8034E5 (a switch in .text,
//     bounded) that waits on the script counters 0x903848.., the message
//     request, the wait word, a file or an effect, calls two or three engine
//     functions and sets the next step. The object hook calls
//     Scena15_Objects[object +0x86] (object, row); the step and arrive hooks
//     answer in al.
//   - Chapter 16's object hook calls Scena16_Objects[object +0x86].
//   - Chapter 17 (the staff roll): the frame's states 0 and 1 set up area 0xC7;
//     state 2 jumps through Scena17_Parts on the s8 0x8034E3 to three parts,
//     each a table of steps on MoveScript_Var7 (Scena17_Part1Steps,
//     Part2Steps, Part3Steps). The parts draw: a fade, a disc of rays, a
//     letterbox, the scrolling roll of names from Scena17_RollLines in a
//     font of Scena17_GlyphWidths. The last step restarts the task at
//     Scena17_EndTask, which runs Scena17_EndSteps on Game_Step: the story
//     flags and a return to chapter 15's area 0x8F, then a restart to Boot_Task.
//   - Chapters 18 and 19: a frame, a run table of one entry, an object table of
//     one bare ret; 19's one run places an effect on a key.
//
// Every call goes through the harness (SH_CALL / SH_AT), so the start-up fuzz
// can stand recorders in for ours as for the originals' copies, and every
// cell is read where and when the original reads it. The .data tables are
// read in place and unchecked as the original reads them; where the original
// would jump to what is not code, ours aborts (CodeAt). No divergence: each
// function is a faithful replacement; the latent defects are described in the
// doc, section 7.
#include "game/scena_sc15.h"

#include <bit>
#include <cstdint>
#include <cstring>
#include <vector>

#include "bof3/symbols.gen.h"
// Rebound 2026-09-28 (round ten's cleanup, docs/round-10-cleanup.md item 1):
// every constant here whose target is ours reads bof3::addr::<Name>. The values
// are unchanged - the fuzz keys on them - and the comments' "nobody owns" is as
// of the wave that wrote them.
#include "game/move_script_bytes.h"
#if defined(BOF3X_BASED)
#include "game/arena_alloc.h"
#endif
#include "game/record_views.h"
#include "game/records.h"
#include "game/scena_sc15_callees.h"
#include "game/scenario_harness.h"
#include "game/widescreen.h"
#include "hook/detour.h"
#include "hook/log.h"
#include "input/sigma.h"

#define SC15_EXPORT extern "C" __attribute__((disable_tail_calls))

namespace {

using namespace scena_sc15;
using std::uint32_t;

// DIVERGENCE DIV-0148: the staff roll of the language played. A layer built
// from a US or PAL disc carries its release's roll as kind 17 (FIRST.DAT,
// tools/exe_roll.py): the lines and text, which .data cannot hold (its pointer
// words are the PC's, Scena17_RollLines included). Taken when the chunk is
// walked (ScenaSc15_RollApply): the lines as addresses into our copy of the
// text, the -1 after them, then the 15 entries the draw reads past it
// (Scena17_RollLines' 367 hold the PC's 351, its -1 and 15 more): the
// release's 14 - the end card is the fifth - and a 0 for the 15th, the
// section's next word, drawn below the screen. Empty without the chunk (the
// original text, a Japanese or PSP layer): .data's table, the Japanese roll.
constexpr char kRollMagic[8] = {'B', 'O', 'F', '3', 'X', 'R', 'L', '2'};
constexpr uint32_t kRollMinLines = 100, kRollMaxLines = 1024, kRollMaxText = 0x4000, kRollAfter = 14, kRollAhead = 15;
// The roll's words (g_roll_lines) name the text: in the based build its bytes
// come from the game's heap, the arena inside the window
// (docs/based-image-design.md 5.2).
#if defined(BOF3X_BASED)
std::vector<unsigned char, ::bof3::ArenaAllocator<unsigned char>> g_roll_text;
#else
std::vector<unsigned char> g_roll_text;
#endif
}  namespace scena_sc15 { std::vector<uint32_t> g_roll_lines; }
namespace {
void LoadRoll(unsigned tag, const unsigned char* payload, unsigned size) {
    if (tag != 1) bof3::Fatal("DIV-0148: a staff-roll chunk of tag %u (only 1 is a roll; rebuild the language)", tag);
    const std::vector<unsigned char> raw(payload, payload + size);
    uint32_t n = 0, t = 0;
    if (raw.size() < 16 || std::memcmp(raw.data(), kRollMagic, 8) != 0)
        bof3::Fatal("DIV-0148: the staff-roll chunk is not a roll (rebuild the language)");
    std::memcpy(&n, raw.data() + 8, 4);
    std::memcpy(&t, raw.data() + 12, 4);
    const uint32_t words = n + kRollAfter;
    if (n < kRollMinLines || n > kRollMaxLines || t > kRollMaxText || raw.size() != 16u + 4u * words + t)
        bof3::Fatal("DIV-0148: the staff-roll chunk holds %u lines and %u text bytes in %u bytes", n, t, (unsigned)raw.size());
    g_roll_text.assign(raw.begin() + 16 + 4 * words, raw.end());
    scena_sc15::g_roll_lines.assign(n + 1 + kRollAhead, 0);
    for (uint32_t i = 0; i < words; ++i) {
        uint32_t w;
        std::memcpy(&w, raw.data() + 16 + 4 * i, 4);
        if (w == 0) continue;
        if (w > t || std::memchr(g_roll_text.data() + (w - 1), 0, t - (w - 1)) == nullptr)
            bof3::Fatal("DIV-0148: the staff-roll chunk's word %u starts at text offset %u with no NUL after it", i, w - 1);
        scena_sc15::g_roll_lines[i < n ? i : i + 1] =
            Low32(g_roll_text.data() + (w - 1));
    }
    scena_sc15::g_roll_lines[n] = 0xFFFFFFFFu;
    bof3::Log("DIV-0148: the language's staff roll, %u lines (%u text bytes)", n, t);
}

}  // namespace

// ===========================================================================
// Chapter 15

// ===========================================================================
// Chapter 16's object hook

// ===========================================================================
// Chapter 17: the staff roll

namespace {

// DIVERGENCE DIV-0207 (the owner, 2026-11-07): the ending's disc stops growing
// at kFinRadius and the darkness outside it stays at level 0xFF - the camp
// scenes' night - under the Fin panel, instead of Capcom's growth to 1,200
// and the level lightened to 0x80 over step 6. Draw-only: the steps, their
// counts and the script are the original's. Armed after the self-test
// (PatchBytes "FinNight"); BOF3X_ORIGINAL=FinNight (or BOF3X_OFF) gives the
// original's disc back.
}  namespace scena_sc15 { unsigned char g_fin_night = 0; }  namespace {
constexpr unsigned kFinRadius = 1000;

}  // namespace

// ===========================================================================
// Chapters 18 and 19

void ScenaSc15_RollApply(unsigned tag, const unsigned char* payload, unsigned size) { LoadRoll(tag, payload, size); }

void ScenaSc15_Inject() {
    if (bof3::WantsShadow("scena_sc15")) scena_sc15::SelfTest();
    {   // DIV-0207: armed after the self-test, which compared Capcom's disc.
        static const std::uint8_t was = 0, is = 1;
        bof3::PatchBytes("FinNight", &scena_sc15::g_fin_night, &was, &is, 1);
        bof3::Log("DIV-0207    the ending's disc held at %u, the night kept under the Fin panel: %s", kFinRadius,
                  scena_sc15::g_fin_night ? "on" : "OFF (BOF3X_ORIGINAL=FinNight)");
    }
}
