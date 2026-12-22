// Moved here by tools/move_funcs.py from area_backdrop.cpp, effect_5a.cpp, gfx_frame.cpp, magic_c1.cpp, shell.cpp, win_main.cpp (docs/source-layout-round.md).
#include "game/platform/magic_080.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>

#include "audio/mp3.h"
#include "bof3/symbols.gen.h"
#include "common/asm_name.h"
#include "common/cache_manifest.h"   // the install's kind (docs/exe-retire-round.md X1)
#include "common/home.h"             // the F11 frames' folder on Android (SaveFrameBesideDll)
#include "common/strto32.h"
#include "game/achievements/achievements.h"
#include "game/cheats.h"
#include "game/notice/notice.h"
#include "game/area_backdrop_callees.h"
#include "game/display_setup.h"
#include "game/effect_5a_callees.h"
#include "game/function_keys_game.h"
#include "game/game_clock.h"
#include "game/magic_harness.h"
#include "game/move_script_bytes.h"
#include "game/msgbox.h"
#include "game/pause_text.h"
#include "game/platform/game_window.h"
#include "game/platform/magic_080_callees.h"
#include "game/quick_menu.h"
#include "game/record_views.h"
#include "game/records.h"
#include "game/records_gpu.h"
#include "game/register_entry_aarch64.h"
#include "game/scenario_harness.h"
#include "game/shell.h"
#include "game/shell_callees.h"
#include "game/widescreen.h"
#include "game/win_main.h"
#include "hook/cpu_context.h"
#include "hook/detour.h"
#include "hook/exe_host.h"
#include "game/platform/pump_stack.h"
#include "hook/exe_icon.h"
#include "hook/exe_image.h"
#include "hook/host.h"
#include "hook/input_script.h"
#include "hook/log.h"
#include "hook/run_speed.h"
#include "hook/snapshot.h"
#include "hook/stallwatch.h"
#include "hook/statehash.h"
#include "hook/task_census.h"
#include "hook/task_guard.h"
#include "input/bindings.h"
#include "input/function_keys.h"
#include "input/key_codes.h"
#include "render/render_backend.h"
#include "render/interp_ident.h"
#include "render/render_shim.h"
#include "os/os.h"

namespace {

namespace at = magic_080::at;

}  // namespace

using namespace shell;

namespace {

using area_backdrop::g;

void SetDword(unsigned char* p, std::uint32_t v) { std::memcpy(p, &v, sizeof v); }

void SetFloat(unsigned char* p, float v) { std::memcpy(p, &v, sizeof v); }

using U = std::uint32_t;

unsigned char* S() { return Sprite_Current; }

using magic_harness::Mem;

using move_script::Word;

unsigned char* Sc() { return Sprite_Current; }

unsigned char TargetByte() { return Mem(::bof3::Img(at::kTarget))[0]; }

short S16(const unsigned char* at) { return static_cast<short>(move_script::Word(at)); }

void Inc(unsigned char& b) { b = static_cast<unsigned char>(b + 1); }

void Dec(unsigned char& b) { b = static_cast<unsigned char>(b - 1); }

// `fild dword` then `fstp dword`: an integer vertex as a float.
void PutFloat(unsigned char* at, int v) {
    const float f = static_cast<float>(v);
    std::memcpy(at, &f, sizeof f);
}

std::uint32_t RandCall() { return static_cast<std::uint32_t>(MH_CALL(Rand)()); }

// This group's functions and the other units' called by address, as the originals call them: in the game
// Capcom's code or the jmp Inject put there, in the fuzz that address's recorder.
using Fn0 = void (__cdecl*)();

void Call0(std::uint32_t address) { MH_WORD(Fn0, address)(); }

[[noreturn]] void PastTable(const char* who, unsigned phase, unsigned entries) {
    bof3::Fatal("%s: phase %u, past the %u-entry table", who, phase, entries);
}

// A stack table's call, `call [esp + phase * 4]`, unchecked in the original.
void StackCall(const std::uint32_t* phases, unsigned n, unsigned phase, const char* who) {
    if (phase >= n) PastTable(who, phase, n);
    magic_harness::Phase(phases[phase])();
}

}  // namespace

#define C1_EXPORT extern "C" __attribute__((disable_tail_calls))

namespace shell {

namespace {

unsigned char* At(U address) { return Wide(unsigned char*, address); }

std::uint32_t* Longs(U address) { return Wide(std::uint32_t*, address); }

U Addr(const volatile void* p) { return Low32(p); }

U Long(U address) {
    U v;
    std::memcpy(&v, At(address), sizeof v);
    return v;
}

}  // namespace

}  // namespace shell

namespace {

// Strings in the image (.data, read 2026-09-23).
constexpr ::bof3::image::Va kStrSaveOk{0x65DA54};       // "Save OK"

constexpr ::bof3::image::Va kStrFrameRate{0x65DA5C};    // "Frame Rate = %d"

constexpr ::bof3::image::Va kStrLogosAvi{0x65DA6C};     // "LOGOS.AVI"

// The window class's name 0x65DA84 "Bof3" and its icon's 0x65DA8C
// "BOF3_ICON": game_window_win32.cpp.

// DIVERGENCE DIV-0039: the window's title (game_window_native.h, kTitle) and
// the missing-disc box in English, in place of the GBK 0x65DA78 龙战士Ⅲ
// ("Breath of Fire III"), 0x65DA98 请插入龙战士Ⅲ光盘！ ("insert the disc!")
// and 0x65DAB0 错误 ("error"). The originals are GBK bytes handed to the ANSI
// calls, so outside a Chinese locale Windows shows them as mojibake (the
// title as "ÁúÕ½Ê¿¢ó"). This is Windows' chrome, not the game's text, so it
// does not follow BOF3X_LANG.
constexpr const char* kInsertDisc = "Please insert the Breath of Fire III disc.";

constexpr const char* kError = "Breath of Fire III";

constexpr ::bof3::image::Va kStrCapcomAvi{0x65DAB8};    // "CAPCOM.AVI"

constexpr ::bof3::image::Va kStrBof3Exe{0x65DAC4};      // "BOF3.EXE"

const char* StrWinMain(U address) { return Wide(const char*, address); }

// The pacing constants (.rdata): the first deadline's offset, the frame
// period, and the wrap the float deadline is held under.
constexpr double kFirstFrameMs = 33.34;        // double at 0x5C4220

// DIV-0047: the period is the PlayStation's NTSC frame, 1001 / 30 ms
// (29.970 a second), not the port's 33.334 (29.999); and the deadline is
// kept as a base plus a count of frames times the period, in a double -
// never in the float at 0x6BC628 (Frame_Deadline), whose spacing past
// 2^24 ms made the pace depend on the clock's size (known-defects D5;
// DIV-0022 keeps the clock small, this makes the size not matter). The
// float at 0x5C4214, 2^32, was the original's tick wrap; the clock is
// unwrapped into 64 bits below instead. BOF3X_FRAME_MS=n (tooling, 1..1000)
// sets another period: 33.334 is the port's own.
constexpr double kFrameMs = 1001.0 / 30.0;     // the original's: double 33.334 at 0x5C4218

double g_frame_ms = kFrameMs;

// PROTOTYPE (render/interp.h): BOF3X_INTERP_DUMP=<dir> writes the picture
// just shown, <dir>\<Frame_Counter>_<what>.bmp, for the two passes in every
// 100 - a frame, the in-between after it, the next frame, its in-between.
void InterpDump(const wchar_t* what) {
    static wchar_t dir[200];
    static int on = -1;
    static unsigned every = 100;
    if (on < 0) {
        // Through the seam (os/os.h): the directory's name widened a byte a
        // character, which holds for the plain paths tooling passes.
        char name[200] = "", n[16] = "";
        on = bof3::os::GetEnv("BOF3X_INTERP_DUMP", name, sizeof name) > 0 ? 1 : 0;
        for (int i = 0; i < 199 && name[i]; ++i) dir[i] = static_cast<wchar_t>(static_cast<unsigned char>(name[i]));
        // BOF3X_INTERP_DUMP_EVERY=<n> for a denser sample than every 100.
        if (bof3::os::GetEnv("BOF3X_INTERP_DUMP_EVERY", n, sizeof n) > 0 && std::atoi(n) > 1) every = static_cast<unsigned>(std::atoi(n));
        if (on) bof3::Log("interp      dump on, every %u frames", every);   // nothing when unset: the default log is unchanged
    }
    const unsigned fc = static_cast<unsigned>(Frame_Counter);
    if (!on || fc % every > 1) return;
    wchar_t path[260];
    swprintf(path, 260, L"%ls/%06u_%ls.bmp", dir, fc, what);
    const bool ok = render::SaveFrame(path);
    static int said;
    if (said < 4) {
        ++said;
        bof3::Log("interp      dump %ls: %s", path, ok ? "saved" : "NOT saved");
    }
}

// DIV-0048: F1 toggles double speed - the period halved, so two logic
// frames run per frame of wall time. Logic counts frames and reads no
// clock, so what the game computes is the same; when drawing cannot keep
// up the loop skips presents as it does catching up after a stall. Read by
// the loop, which rebases the deadline when it changes. BOF3X_SPEED=n
// (tooling, 1..64) starts a run at that speed - for scripted runs nobody
// watches (input_run.py --speed); F1 then toggles between 1 and 2 as ever.
int g_speed = 1;

// True while the speed is the one BOF3X_SPEED started the run at: only then
// does the loop hold x1 for a playing stream (run_speed.h - tooling, for runs
// nobody hears). F1 clears it: a player's x2 is held only in the frames a
// scene waits on the stream (DIV-0048 as amended 2026-12-09), not for a
// stream that plays (round thirteen's review, item 1).
bool g_speed_scripted = false;

// BOF3X_LATE_EVERY=<n> (tooling): the pass at each Frame_Counter that is n - 1
// past a multiple of n is taken as late and not drawn, as on a machine that
// cannot keep the period. For the in-between after a late frame
// (docs/frame-interpolation.md section 6, item 18). 0: off.
unsigned g_late_every = 0;
bool g_late_log = false;   // with BOF3X_LATE_EVERY or BOF3X_FPS_LOG: a line for each present DIV-0237 adds
bool g_fps_log = false;   // BOF3X_FPS_LOG=1 (tooling): drawn and logic frames a second, to the log
bool g_frame_log = false; // BOF3X_FPS_LOG=2 (tooling): that, and a "frame" line for every pass (tools/frame_times.py)

#if defined(BOF3X_BASED)
// The overlay's lines of ours: Overlay_Text, a word of the game, names each
// (the F1 and F11 handlers below), so in the based build they lie in the
// room of ours, as a string literal of ours (outside the window) cannot
// (docs/based-image-design.md 5.1, 5.2; Low32's Fatal, common/image_base.h).
// The 32-bit and narrow builds keep the literals, their code unchanged.
BOF3_IN_WINDOW(const char[sizeof "Speed x2"], kStrSpeed2, {"Speed x2"});
BOF3_IN_WINDOW(const char[sizeof "Speed x1"], kStrSpeed1, {"Speed x1"});
BOF3_IN_WINDOW(const char[sizeof "HP and AP restored"], kStrRefill, {"HP and AP restored"});
BOF3_IN_WINDOW(const char[sizeof "Ranked: no cheats"], kStrNoCheats, {"Ranked: no cheats"});
BOF3_IN_WINDOW(const char[sizeof "Frame saved"], kStrFrameSaved, {"Frame saved"});
BOF3_IN_WINDOW(const char[sizeof "Frame not saved"], kStrFrameNotSaved, {"Frame not saved"});
#else
constexpr const char* kStrSpeed2 = "Speed x2";

constexpr const char* kStrSpeed1 = "Speed x1";

constexpr const char* kStrRefill = "HP and AP restored";

constexpr const char* kStrNoCheats = "Ranked: no cheats";

constexpr const char* kStrFrameSaved = "Frame saved";

constexpr const char* kStrFrameNotSaved = "Frame not saved";
#endif

constexpr ::bof3::image::Va kEnvBase{0x903880};   // the two display-environment pairs

constexpr U kEnvStride = 0x90;

constexpr int kOverlayFrames = 0x78;

// DIV-0034: how far behind the clock the deadline may fall before it restarts.
constexpr double kMaxDebtMs = 500.0;

// DIV-0032's styles, placements and F8's mode change, and DIV-0042's
// placement file: game_window.cpp and game_window_win32.cpp.

// GetTickCount through the import slot, as the original reads it: DIV-0022's
// clock lives in that slot. The slot is a 32-bit code word (Windows' function
// on i686, a function of ours on x86-64, an own-page token in the based
// build), so it is read as 4 bytes and called through CodeFn, as file.cpp's
// GetDriveTypeA and d3d.cpp's Import read theirs. Native() widened it as data:
// in the based build window + token, a call into the no-access window (WC4-r's
// first route, 2026-12-03, own-page entry 17 from Game_WinMain).
using TickFn = std::uint32_t(__stdcall*)(void);
std::uint32_t Tick() {
    std::uint32_t word;
    std::memcpy(&word, &Imp_GetTickCount, sizeof word);
    return CodeFn(TickFn, word)();
}

// DIV-0032: the overlays. Display_TextOut needs the back buffer's GDI
// device context; the backend's surface has none, so with the backend's
// back buffer in the slot the text is logged, and with Capcom's
// (BOF3X_ORIGINAL=Display_Setup) it is drawn as it was.
bool BackBufferIsOurs() {
    U n = 0;
    render::Surface* const* all = render::AllSurfaces(&n);
    for (U i = 0; i < n; ++i)
        if (static_cast<const void*>(all[i]) == DDraw_BackBuffer) return true;
    return false;
}

void Overlay(const char* text) {
    if (BackBufferIsOurs()) bof3::Log("overlay     %s", text);
    else Display_TextOut(0, 0, text);
}

unsigned g_pad_reset_held = 0;

void PadReset_Frame() {
    if ((Input_Held & 0x900) != 0x900) {
        g_pad_reset_held = 0;
        return;
    }
    if (g_pad_reset_held != 60) {
        ++g_pad_reset_held;
        return;
    }
    g_pad_reset_held = 0;
    Game_RestartFlag = 1;
    bof3::Log("DIV-0152    Start + Select held 60 frames: back to the title at Frame_Counter %u",
              static_cast<std::uint32_t>(Frame_Counter));
}

}  // namespace

// shell's callee seam, moved here from shell.cpp by tools/retire_shells.py
// (docs/source-layout-round.md 5): the group's lowest function lives in this file.
namespace shell {
namespace {

}  // namespace

const Callees kOriginals = {
    Pad_Read,
    Crt_fopen, Crt_fgets, Crt_atoi, Crt_sscanf, Crt_fclose,
    Cfg_SetKeyTable, Cfg_SetDefaultKeys,
    Crt_sprintf, ::bof3::Img(Shell_ImportGetDriveType_addr),
    Gte_InitGeom, Gte_SetGeomOffset, Gte_SetGeomScreen, DInput_Init,
    CodeFn(void (__cdecl*)(void*), ::bof3::Code(kSoundSetup.v)), Port_DroppedCall,
    Gpu_SetDefDrawEnv, Gpu_SetDefDispEnv, Gfx_InitBufferBlock, Gfx_BeginFrame, Task_SetStackBase,
    Gpu_ClearOTagR, Gpu_AddPrim,
};
Callees g = kOriginals;

}  // namespace shell

// F11: the last frame presented, as bof3x-frame-<Frame_Counter>.bmp (render::SaveFrame), beside the DLL (the module
// path's parent by std::filesystem: either separator), on Android in the home; a frame not written says why in the log.
void SaveFrameBesideDll() {
    const unsigned frame = static_cast<unsigned>(Frame_Counter);
    std::string self;
    std::filesystem::path dir;
#if defined(__ANDROID__) || defined(__APPLE__)   // libmain.so's folder is the app's library folder, which the app cannot write; bof3x.app is not written to (common/home.h)
    dir = std::filesystem::path(bof3x::HomeDir());
#else
    if (bof3::os::ModulePath(reinterpret_cast<const void*>(&SaveFrameBesideDll), &self))
        dir = bof3::os::PathOfUtf8(self.c_str()).parent_path();
#endif
    wchar_t name[40]; std::swprintf(name, sizeof name / sizeof name[0], L"bof3x-frame-%u.bmp", frame);
    const std::wstring path = dir.empty() ? std::wstring() : (dir / name).wstring();
    bool ok = false;
    if (path.empty()) {
        bof3::Log("F11         frame %u NOT saved: the folder of this module is not known", frame);
    } else if (path.size() >= bof3::os::kMaxPath) {   // the port's MAX_PATH, as before
        bof3::Log("F11         frame %u NOT saved: the path is %u characters, the limit is %u", frame, static_cast<unsigned>(path.size()), static_cast<unsigned>(bof3::os::kMaxPath - 1));
    } else {
        ok = render::SaveFrame(path.c_str());
        bof3::Log("F11         frame %u %s %s", frame, ok ? "saved to" : "NOT saved:", bof3::Utf8Path(path.c_str()).text);
    }
    Overlay_Frames = kOverlayFrames;
    Overlay_Text = ok ? kStrFrameSaved : kStrFrameNotSaved;
}

// original 0x4FC330: the kind-2 task. A two-entry stack table by +1:
// Magic080_Start, Magic080_Run.
C1_EXPORT void __cdecl Magic080_Task(void) {
    static constexpr std::uint32_t kPhases[2] = {bof3::addr::Magic080_Start, bof3::addr::Magic080_Run};
    StackCall(kPhases, 2, Sc()[1], "Magic080_Task");
}

// original 0x4FC360: the task at (Field_Kind2X, Field_Kind2Z) and the map's
// elevation there; +0xB Rand & 0x3F (0 picks the text); +9 0x30; +1 on.
C1_EXPORT void __cdecl Magic080_Start(void) {
    rv::Store(rv::Current<records::BattleTask>()->x, static_cast<std::int32_t>(Field_Kind2X));
    rv::Store(rv::Current<records::BattleTask>()->z, static_cast<std::int32_t>(Field_Kind2Z));
    const unsigned char* const s = Sc();
    const records::BattleTask* const ts = rv::AsConst<records::BattleTask>(s);
    const std::int32_t h = MH_CALL(AreaMap_Elevation)(ts->x, ts->z);
    rv::Store<unsigned>(rv::Current<records::BattleTask>()->height_whole, static_cast<unsigned>(h));
    const std::uint32_t r = RandCall();
    Sc()[0xB] = static_cast<unsigned char>(r & 0x3F);
    Sc()[9] = 0x30;
    Inc(Sc()[1]);
}

// original 0x4FC3C0: the screen point, its x 0x24 to the left; the glyph row
// (+0xB not 0) or the text (0); +9 down, at 0 the target's flag 0x40, the
// done flag, the task freed.
C1_EXPORT void __cdecl Magic080_Run(void) {
    MH_CALL(BattleActor_UpdateScreenXY)();
    rv::Store<unsigned>(rv::Current<records::BattleTask>()->screen_x, static_cast<std::uint16_t>(rv::Current<records::BattleTask>()->screen_x) - 0x24u);
    if (Sc()[0xB] != 0)
        Call0(bof3::addr::Magic080_DrawGlyphs);
    else
        Call0(bof3::addr::Magic080_DrawText);
    Dec(Sc()[9]);
    if (Sc()[9] != 0) return;
    MH_CALL(Battle_SetTargetFlag40)(TargetByte());
    Mem(::bof3::Img(at::kFlags))[0] |= 4;
    MH_CALL(BattleTask_FreeCurrent)();
}

// original 0x4FC420: six characters, one from the head of each string the
// six pointers at 0x66A3C8 name (its first byte & 0x7F, its second: the
// character's code at +0x16), each a code-0x6C primitive 12 wide and 12 high
// from the screen point (+0x2E, +0x30) on, grey 0x80, CLUT (0, 0x1E0),
// committed to slot 2.
C1_EXPORT void __cdecl Magic080_DrawText(void) {
    for (unsigned i = 0; i < 6; ++i) {
        unsigned char* const p = Gfx_PacketNext;
        MH_CALL(Gpu_SetCode6C)(p);
        const unsigned x = i * 12;
        rv::Store<unsigned>(rv::As<records::GpuGlyph>(p)->x0, static_cast<std::uint16_t>(rv::Current<records::BattleTask>()->screen_x) + x);
        rv::Store<unsigned>(rv::As<records::GpuGlyph>(p)->y0, static_cast<std::uint16_t>(rv::Current<records::BattleTask>()->screen_y));
        rv::Store<unsigned>(rv::As<records::GpuGlyph>(p)->x1, static_cast<std::uint16_t>(rv::Current<records::BattleTask>()->screen_x) + x + 12);
        rv::Store<unsigned>(rv::As<records::GpuGlyph>(p)->y1, static_cast<std::uint16_t>(rv::Current<records::BattleTask>()->screen_y));
        rv::Store<unsigned>(rv::As<records::GpuGlyph>(p)->x2, static_cast<std::uint16_t>(rv::Current<records::BattleTask>()->screen_x) + x);
        rv::Store<unsigned>(rv::As<records::GpuGlyph>(p)->y2, Word(Sc() + 0x30) + 12u);
        rv::Store<unsigned>(rv::As<records::GpuGlyph>(p)->x3, static_cast<std::uint16_t>(rv::Current<records::BattleTask>()->screen_x) + x + 12);
        rv::Store<unsigned>(rv::As<records::GpuGlyph>(p)->y3, Word(Sc() + 0x30) + 12u);
        p[4] = 0x80;
        p[5] = 0x80;
        p[6] = 0x80;
        const unsigned char* const str = Magic080_TextPointers[i];
        rv::Store<unsigned>(rv::As<records::GpuGlyph>(p)->glyph, ((str[0] & 0x7Fu) << 8) + str[1]);
        rv::Store<unsigned>(rv::As<records::GpuGlyph>(p)->clut, MH_CALL(Gpu_GetClut)(0, 0x1E0));
        p[0xC] = 0;
        p[0xD] = 0;
        p[0x14] = 12;
        p[0x15] = 0;
        p[0x1C] = 0;
        p[0x1D] = 12;
        p[0x24] = 12;
        p[0x25] = 12;
        MH_CALL(Gfx_CommitPrim)(2, 0x28);
    }
}

// original 0x4FC540: seven glyphs, textured quads 12 wide and 12 high from
// the screen point on, grey 0x80, page (0x3C0, 0) with blend 1, CLUT (0,
// 0x1E0), each cell's u / v the byte pair at 0x65DA28 + 4 i / + 2; slot 2.
C1_EXPORT void __cdecl Magic080_DrawGlyphs(void) {
    for (unsigned i = 0; i < 7; ++i) {
        unsigned char* const p = Gfx_PacketNext;
        MH_CALL(Gpu_SetPolyFT4)(p);
        const int x0 = static_cast<int>(i * 12), x1 = x0 + 12;
        PutFloat(p + 8, S16(Sc() + 0x2E) + x0);
        PutFloat(p + 0xC, S16(Sc() + 0x30));
        PutFloat(p + 0x18, S16(Sc() + 0x2E) + x1);
        PutFloat(p + 0x1C, S16(Sc() + 0x30));
        PutFloat(p + 0x28, S16(Sc() + 0x2E) + x0);
        PutFloat(p + 0x2C, S16(Sc() + 0x30) + 12);
        PutFloat(p + 0x38, S16(Sc() + 0x2E) + x1);
        p[4] = 0x80;
        p[5] = 0x80;
        p[6] = 0x80;
        PutFloat(p + 0x3C, S16(Sc() + 0x30) + 12);
        rv::Store<unsigned>(rv::As<records::GpuPolyFT4>(p)->tpage, MH_CALL(Gpu_GetTPage)(0, 1, 0x3C0, 0));
        rv::Store<unsigned>(rv::As<records::GpuPolyFT4>(p)->clut, MH_CALL(Gpu_GetClut)(0, 0x1E0));
        const unsigned char* const uv = Magic080_GlyphCells + 4 * i;
        p[0x14] = uv[0];
        p[0x15] = uv[2];
        p[0x24] = static_cast<unsigned char>(uv[0] + 12);
        p[0x25] = uv[2];
        p[0x34] = uv[0];
        p[0x35] = static_cast<unsigned char>(uv[2] + 12);
        p[0x44] = static_cast<unsigned char>(uv[0] + 12);
        p[0x45] = static_cast<unsigned char>(uv[2] + 12);
        MH_CALL(Gfx_CommitPrim)(2, 0x48);
    }
}

// original 0x4FC6A0; called once a pass of WinMain's message loop
// (InputScript_Latch's DeviceLatch, or Capcom's WinMain at 0x4FCDDE). Pad_Read's
// low word is pad 1: Input_Previous gets Input_Held as it stood after the
// read, Input_Held the new word, Input_Pressed the bits that went down. The
// high word - which Pad_Read never sets - the same for pad 2 at 0x7E1BF0.
extern "C" void __cdecl Input_Latch(void) {
    const U word = shell::g.pad_read();
    const std::uint16_t now1 = static_cast<std::uint16_t>(word);
    const std::uint16_t was1 = Input_Held;
    Input_Held = now1;
    Input_Previous = was1;
    Input_Pressed = static_cast<std::uint16_t>((was1 ^ now1) & now1);
    const std::uint16_t now2 = static_cast<std::uint16_t>(word >> 16);
    const std::uint16_t was2 = Input2_Held;
    Input2_Previous = was2;
    Input2_Held = now2;
    Input2_Pressed = static_cast<std::uint16_t>((was2 ^ now2) & now2);
}

// The window's side of the game (game_window.h): what Game_WndProc did for
// each message, now for both window paths. Game_WndProc itself - the Win32
// path's class procedure, original 0x4FC6F0 - is in game_window_win32.cpp.

// DIV-0033 on macOS and Linux (game_window.cpp Pump): a window that opens
// without the focus never gets the activation the loop waits for - on macOS a
// windowed window started by another process (the launcher, a harness) is not
// made key; on Linux a compositor need not focus a window it maps. The
// loop starts as a deactivation under DIV-0033 leaves it: App_Active set, the
// pads zeroed until the window is in front (WinMain_InputAllowed). App_Active
// 0 under DIV-0033 means no activation came yet: a deactivation leaves it set.
void WinGame_StartUnfocused() {
    if (!win_main::g_background || App_Active) return;
    App_Active = 1;
    win_main::g_foreground = false;
    bof3::Log("game_window: the window opened without the focus: the loop runs unfocused (DIV-0033)");
}

// WM_DESTROY's half: the loop leaves on Game_QuitFlag.
void WinGame_Close() { Game_QuitFlag = 1; }

// WM_SIZE's half. DIV-0042: the target follows the client, between frames.
void WinGame_ClientSized(unsigned cw, unsigned ch) {
    if (DisplaySetup_TargetScale() == 0) return;
    if (cw && ch) render::RequestScale(DisplaySetup_ScaleForClient(cw, ch));
}

// WM_ACTIVATEAPP's half (the Win32 path also sets the focus).
void WinGame_Activate(bool active) {
    if (active) {
        if (App_WasInactive) Sound_ResumeAll();
        App_Active = 1;
        win_main::g_foreground = true;
    } else {
        win_main::g_foreground = false;
        if (win_main::g_background) {
            // DIV-0033: nothing stops. The pads read zero from here on
            // (WinMain_InputAllowed) until the next activation.
        } else {
            App_WasInactive = 1;
            App_Active = 0;
            Sound_PauseAll();
        }
    }
}

namespace {

// One function key's action (input/function_keys.h; -1 for a key that holds
// none), from a key message or a pad press (WinGame_Key, WinGame_PadActions):
// the same code either way. `repeat`: a held key's auto-repeat (bit 30 of a
// WM_KEYDOWN's lParam); a pad press never is one.
void WinGame_Action(int act, bool repeat) {
    using bof3x::input::FnAction;
    const auto Is = [act](FnAction a) { return act == static_cast<int>(a); };
    // DIVERGENCE (the quicksave round's draft D, docs/quicksave.md, section QM): F5
    // opens the quick menu, pausing; while it is open every key is its own.
    // The pause's keys close it too: Escape did as cross, before it was the pause.
    if (bof3::QuickMenu_Key(Is(FnAction::kQuickMenu), Is(FnAction::kPause), repeat)) return;
    // DIVERGENCE DIV-0240: a held pause key's repeats do nothing. They were
    // presses like any other, so a held key paused, went to the title and quit.
    if (Is(FnAction::kPause) && repeat) return;
    const bool was_paused = Game_Paused != 0;
    if (was_paused && !Is(FnAction::kPause)) {
        Game_Paused = 0;
        Sound_ResumeAll();
    }
    if (Is(FnAction::kPause)) {
        if (!was_paused) {
            Game_Paused = 1;
            Sound_PauseAll();
        } else {
            Game_Paused = 0;
            if (Title_LogoState == 0 && Title_Fade == 0) Game_RestartFlag = 1;
            else Game_QuitFlag = 1;
        }
        return;
    }
    if (Is(FnAction::kWindow)) {
        if (Desktop_Width > 640 && Desktop_Height > 480) {
            Display_Changed = 1;
            Cfg_Fullscreen ^= 1;
            game_window::ApplyMode();   // DIV-0032: no teardown, no set-up
            Cursor_Sync();
        }
        return;
    }
    // DIVERGENCE DIV-0040: F7 (the next renderer device, re-made, and its
    // name on screen) and F11 (the frame-rate readout) do nothing - the
    // owner, 2026-09-23: not needed as keys. With the backend there is
    // one device, and neither readout could be drawn (DIV-0032). Like
    // any other key they still end a pause, above.
    // DIVERGENCE (the quicksave round's draft A, docs/quicksave.md 6): F6
    // quicksaves and F7 quick-loads - asked here, run by the loop between
    // two logic frames (Snapshot_Pending), never mid-frame. A held key's
    // repeats ask nothing more.
    // The reading row's study key (docs/reading-row.md 3.5; BOF3X_RUBY_KEY,
    // F4 by default): shows and hides the reading rows' glyphs. Ours; a
    // key Capcom left unbound.
    if (Is(FnAction::kRows)) {
        MsgBox_ReadingRowKey(repeat);
        return;
    }
    // DIVERGENCE DIV-0265: Auto Text on or off (F2 by default).
    if (Is(FnAction::kAutoText)) {
        MsgBox_AutoTextKey(repeat);
        return;
    }
    if (Is(FnAction::kQuicksave)) {
        if (!repeat) bof3::Snapshot_RequestTake();
        return;
    }
    if (Is(FnAction::kQuickload)) {
        if (!repeat) bof3::Snapshot_RequestLoad(0x10);
        return;
    }
    // Capcom's F12: a held key's repeats write again, as they always did.
    if (Is(FnAction::kSaveWrite)) {
        Save_QuickWrite();
        Overlay_Frames = kOverlayFrames;
        Overlay_Text = StrWinMain(::bof3::Img(kStrSaveOk.v));
        return;
    }
    // F11: the frame to a file (render::SaveFrame). Tooling, not a
    // divergence: DIV-0040 made the key nothing, and nothing of the
    // game's changes.
    if (Is(FnAction::kPicture)) {
        if (!repeat) SaveFrameBesideDll();
        return;
    }
    // DIVERGENCE DIV-0275: the triggered cheats, with no key by default. The
    // window loop runs between two logic frames, so a record is never changed
    // under the game's hands; the fish is landed by its own panel's next frame.
    if (Is(FnAction::kCheatRefill) || Is(FnAction::kCheatFish)) {
        if (repeat) return;
        if (bof3::Achievements_RankedSession()) {
            Overlay_Frames = kOverlayFrames;
            Overlay_Text = kStrNoCheats;
        } else if (Is(FnAction::kCheatFish)) {
            Cheats_FishAsk();
        } else if (Cheats_RefillParty()) {
            Cheats_TriggerUsed("the party's HP and AP are restored");
            Overlay_Frames = kOverlayFrames;
            Overlay_Text = kStrRefill;
        }
        return;
    }
    // DIV-0048: F1 toggles double speed; a held key's repeats (bit 30 of
    // lparam, the previous state) do not toggle it back.
    if (Is(FnAction::kSpeed)) {
        if (!repeat) {
            g_speed = g_speed == 1 ? 2 : 1;
            g_speed_scripted = false;
            Overlay_Frames = kOverlayFrames;
            Overlay_Text = g_speed == 2 ? kStrSpeed2 : kStrSpeed1;
            bof3::Log("DIV-0048    speed x%d (F1) at Frame_Counter %u", g_speed, static_cast<std::uint32_t>(Frame_Counter));
        }
        return;
    }
}

// Once a pass of WinMain's loop, after the message step: each action whose
// pad input went down (FunctionKeys_PadPressed), as if its key went down -
// never while the window is not in front (DIV-0033's rule for the pad words,
// and the original's freeze, App_Active) - in kFnOrder.
void WinGame_PadActions() {
    const unsigned fired = bof3::FunctionKeys_PadPressed(App_Active != 0 && win_main::g_foreground);
    if (fired == 0) return;
    for (bof3x::input::FnAction a : bof3x::input::kFnOrder)
        if (fired & (1u << static_cast<int>(a))) WinGame_Action(static_cast<int>(a), false);
}

}  // namespace

// WM_KEYDOWN's: `vk` its wParam, `lparam` its lParam.
// DIVERGENCE DIV-0240: the key's action is the
// function keys' table's (game/function_keys_game.h), not a fixed F key's.
void WinGame_Key(unsigned vk, std::int32_t lparam) {
    bof3::InputScript_RecordKey(vk, lparam);   // BOF3X_RECORD only
    WinGame_Action(bof3::FunctionKeys_ActionOfKey(vk, lparam), (lparam & (1 << 30)) != 0);
}

extern "C" void __cdecl Cursor_Sync(void) {
    if (Cfg_Fullscreen) {
        if (Cursor_Hidden == 1) {
            game_window::ShowPointer(false);
            Cursor_Hidden = 0;
        }
    } else if (Cursor_Hidden == 0) {
        game_window::ShowPointer(true);
        Cursor_Hidden = 1;
    }
}

extern "C" int __stdcall Game_WinMain(void* hinstance_, void* /*hprev*/, char* /*cmdline*/, int /*show*/) {
    void* const hinstance = hinstance_;
    mp3dec::CompareAtStart();  // DIV-0091: BOF3X_MP3_COMPARE - the runtime's heap exists from here
    win_main::g_loop_ours = true;
    {
        char text[32];
        if (bof3::os::GetEnv("BOF3X_BACKGROUND", text, sizeof text) > 0 && text[0] == '0') win_main::g_background = false;
        const std::uint32_t n = bof3::os::GetEnv("BOF3X_FRAME_MS", text, sizeof text);
        if (n > 0) {
            char* end = nullptr;
            const double v = n < sizeof text ? std::strtod(text, &end) : 0.0;
            if (end == nullptr || *end != '\0' || !(v >= 1.0 && v <= 1000.0)) bof3::Fatal("BOF3X_FRAME_MS must be 1..1000");
            g_frame_ms = v;
        }
        if (bof3::os::GetEnv("BOF3X_FPS_LOG", text, sizeof text) > 0 && (text[0] == '1' || text[0] == '2')) {
            g_fps_log = true;
            g_frame_log = text[0] == '2';
        }
        if (bof3::os::GetEnv("BOF3X_LATE_EVERY", text, sizeof text) > 0 && std::atoi(text) > 1) {
            g_late_every = static_cast<unsigned>(std::atoi(text));
            bof3::Log("WinMain: BOF3X_LATE_EVERY: one pass in %u is not drawn", g_late_every);
        }
        g_late_log = g_late_every != 0 || g_fps_log;
        const std::uint32_t sn = bof3::os::GetEnv("BOF3X_SPEED", text, sizeof text);
        if (sn > 0) {
            char* end = nullptr;
            const std::int32_t v = sn < sizeof text ? bof3::StrToL32(text, &end, 10) : 0;
            if (end == nullptr || *end != '\0' || v < 1 || v > 64) bof3::Fatal("BOF3X_SPEED must be 1..64");
            g_speed = static_cast<int>(v);
            g_speed_scripted = g_speed != 1;
            if (g_speed != 1) bof3::Log("DIV-0048    speed x%d from the start (BOF3X_SPEED)", g_speed);
        }
    }
    bof3::Notice_Start();         // achievements-round.md D-1, D-4: BOF3X_NOTICES and BOF3X_NOTICE_TEST, once; before a poster starts
    bof3::Achievements_Start();   // IDEAS I76: BOF3X_ACHIEVEMENTS, once; only in our WinMain, as the frame's call is

    if (!bof3::orig::Disc_Probe(StrWinMain(::bof3::Img(kStrCapcomAvi.v)), StrWinMain(::bof3::Img(kStrBof3Exe.v)))) {
        // DIVERGENCE DIV-0100: the probe's local test is CAPCOM.AVI in the
        // game directory; a disc-only install (.data from a disc-built cache,
        // docs/disc-only-install.md) has no CAPCOM.AVI: its movie is the
        // disc's CAPCOM30.STR, which Fmv_Play falls back to (DIV-0214) and
        // this probe does not look for, so the probe fails for it. Such an
        // install is local whatever the probe says: the root left empty, as
        // the probe's local branch leaves it. On a PC install the original
        // probe decides (DIV-0100's "Reversible?"; review item 2): the
        // cache's [build] install_kind says so (common/cache_manifest.h
        // InstallPcDat; docs/exe-retire-round.md X1), not BOF3.exe beside the
        // game - the hosted build and BOF3X_EXEFILE=1 still ask the file.
        std::string where;
        const bof3x::CacheManifest kind = bof3x::ManifestReadEnvironment(&where);
        if (!kind.error.empty()) bof3::Fatal("DIV-0100: %s", bof3x::ManifestRefusal(kind, where).c_str());
        if (const std::string note = bof3x::ManifestKindNoteOnce(kind); !note.empty()) bof3::Log("DIV-0100    %s", note.c_str());
        if (!bof3::ExeImage_DiscMapped() ||
            bof3x::InstallPcDat(kind, bof3x::InstallAskEngine(!bof3::IsExeHost(), bof3::ExeFile_Present()))) {
            bof3::os::ShowMessage(kError, kInsertDisc, true, false);   // DIV-0039
            return 1;
        }
        File_CdRoot()[0] = 0;
        bof3::Log("DIV-0100    no CAPCOM.AVI and no PC disc: a disc-only install (BOF3X_EXEIMAGE's disc-built image) "
                  "starts as a local install, the CD root empty");
    }
#if defined(BOF3X_BASED) && defined(_WIN32)
    // The based Windows build (the owner's call 6, docs/wide-image-stage-b.md
    // section 7): the executable lies above 4 GB, so the handle the loader
    // gave the entry does not fit the game's 32-bit word. The word holds the
    // image's word base, ImageBase() (0x400000), the value every narrow build
    // and the based ELF (exe_host_posix.cpp, EngineMain) store, so quicksaves
    // and the state hash agree. `hinstance` itself, the native handle, still
    // goes to game_window::Start below; the one reader that hands the word to
    // the system, DInput_Init's call in shell.cpp, is given the native handle.
    Game_HInstance.SetValue(BOF3_VALUE_IN_POINTER(reinterpret_cast<void*>(static_cast<std::uintptr_t>(::bof3::ImageBase()))));
#else
    Game_HInstance.SetValue(hinstance);   // a value, never window + word (docs/based-image-design.md 5.4)
#endif

    // The window class, or SDL's video (game_window.h): where the port
    // registered its class. The window procedure, the FMV player and the
    // set-up are reached through Capcom's addresses, as the original reached
    // them, so that each one's BOF3X_ORIGINAL switch holds on its own under
    // our WinMain: the address is ours when injected and Capcom's when not.
    if (!game_window::Start(hinstance)) return -1;

    bof3::orig::Cfg_Load();
    {
        int w = 0, h = 0, bpp = 0;
        game_window::Desktop(&w, &h, &bpp);
        Desktop_Width = w;
        Desktop_Height = h;
        Desktop_Bpp = bpp;
    }
    if (Desktop_Width == 640 && Desktop_Height == 480) Cfg_Fullscreen = 1;

    // DIV-0032: the window in its mode's style and placement.
    void* const hwnd = game_window::Create(Cfg_Fullscreen != 0);
    Cursor_Sync();

    bof3::orig::Fmv_Play(StrWinMain(::bof3::Img(kStrCapcomAvi.v)), hwnd, Cfg_Fullscreen);
    if (!win_main::g_capcom_movie_only) bof3::orig::Fmv_Play(StrWinMain(::bof3::Img(kStrLogosAvi.v)), hwnd, Cfg_Fullscreen);
    bof3::Log("WinMain: FMVs done, quit flag %d", Game_QuitFlag);

    // A quit during the FMVs returns at once (0x4FCD3A): nothing is set up,
    // so nothing is torn down.
    if (Game_QuitFlag) return 1;
    {
        const int error = bof3::orig::Display_Setup(hwnd, &Cfg_Fullscreen, &Cfg_RenderMode, nullptr);
        if (error) {
            bof3::Log("WinMain: Display_Setup returned %d - the error box, then exit", error);
            Display_Teardown(hwnd);
            Display_ErrorBox(error);
            return 1;
        }
        Cursor_Sync();
        bof3::orig::Game_Init();   // ends in Task_SetStackBase: the task stacks hang from this frame
        bof3::Log("WinMain: display up, Game_Init done, entering the loop");
        bof3::StallWatch_Start(&Frame_Counter);   // BOF3X_STALLWATCH (stallwatch.h)

        // The loop. Small locals on purpose (see the header comment).
        char fps[0x50] = {};
        int frames_drawn = 0;
        std::uint32_t last_fps_tick = 0;
        std::uint32_t logic_at_fps_tick = 0;
        // BOF3X_FPS_LOG: time inside the draw branch (present included) and
        // inside the logic, QueryPerformanceCounter ticks, per second.
        std::int64_t q0 = 0, q1 = 0, q2 = 0;
        const std::uint64_t qpf = bof3::os::CounterFrequency();
        long long draw_ticks = 0, logic_ticks = 0;
        // BOF3X_FPS_LOG: one pass - from the deadline's reading to the next -
        // and the draw and the logic inside it, for the "hitch" line.
        // BOF3X_FPS_LOG=2: when the pass showed its frame and its in-between
        // (0: it did not), and the first pass's start, the "frame" line's zero.
        std::int64_t q_pass = 0, q_first = 0, q_present = 0, q_mid = 0;
        std::int64_t pass_draw = 0, pass_logic = 0;
        // BOF3X_FPS_LOG=2: the wait as a whole, its longest Sound_Tick and
        // the in-between's build and present inside it.
        std::int64_t pass_wait = 0, pass_tick = 0, pass_mid = 0;
        bool quit = false;
        // DIV-0047: the deadline as base + frames * period against the
        // high-resolution clock (GameClock_NowMs: the tick slot steps 15.6 ms
        // at a time, too coarse for a period under that). The tick is still
        // read for the once-a-second frame-rate text, as the original did.
        std::uint32_t last_tick = Tick();
        const auto Now = [&]() {
            last_tick = Tick();
            return GameClock_NowMs();
        };
        double deadline_base = 0.0;
        std::uint64_t deadline_frames = 0;
        int speed = 1;   // the period in force: g_frame_ms / speed (DIV-0048)
        unsigned stream_hold_frames = 0;   // BOF3X_SPEED: frames held at speed 1 for a playing stream
        bool shown_last_pass = false;      // the pass before drew and presented (the in-between, render/interp.h)
        bool drawn_once = false;           // a frame has been recorded: one may wait unshown (DIV-0237)
        while (!quit) {
            task_guard::Forget();   // BOF3X_TASKGUARD: the tasks are made again from outside them
            Task_Create(0, CodeTarget(::bof3::Code(bof3::addr::Boot_Task)));
            deadline_base = Now() + kFirstFrameMs;
            deadline_frames = 0;
            for (;;) {
                bof3::StallWatch_Beat();
                if (Game_QuitFlag) {
                    quit = true;
                    break;
                }
                if (!Game_Paused) bof3::InputScript_Latch();
                else bof3::InputScript_PausedLatch();   // a recipe keeps its frame count through a pause
                // The message step (game_window.h): the port's one
                // PeekMessage and dispatch, or what SDL's pump brought.
                if (!game_window::Pump()) {
                    quit = true;   // WM_QUIT, logged by the step
                    break;
                }
                WinGame_PadActions();   // the function keys' pad inputs (none bound: nothing read)
                if (!App_Active) {
                    q_pass = 0;   // BOF3X_FPS_LOG: time away is no hitch
                    continue;
                }
                if (Game_RestartFlag) {
                    Game_RestartFlag = 0;
                    Task_SetStackBase();
                    break;   // Task_Create again
                }
                // While a stream plays the loop runs at the ordinary period (run_speed.h).
                // A hold of two minutes is no jingle - looping music has the
                // buffer the stream had - and is dropped.
                // F1's speed: the ordinary period only while the game waits on the stream - it
                // asked in the pass before and was told "not ended" (DIV-0048 as amended
                // 2026-12-09). Such a wait is as long as the scene makes it, so the
                // two-minute drop below is the scripted hold's alone.
                const bool waited = bof3::RunSpeed_TakeWaited();
                bool stream_hold = g_speed_scripted ? bof3::RunSpeed_StreamPlaying() : (g_speed != 1 && waited);
                stream_hold_frames = stream_hold && g_speed_scripted ? stream_hold_frames + 1 : 0;
                if (stream_hold_frames > 3600) {
                    bof3::Log("DIV-0048    BOF3X_SPEED: a stream still playing after 3600 frames at Frame_Counter %u; held no longer",
                              static_cast<std::uint32_t>(Frame_Counter));
                    bof3::RunSpeed_StreamForget();
                    stream_hold = false;
                    stream_hold_frames = 0;
                }
                const int want_speed = stream_hold ? 1 : g_speed;
                if (want_speed != speed) {
                    // DIV-0048: the count so far at the old period becomes the
                    // base, so the change starts from the current deadline.
                    deadline_base += static_cast<double>(deadline_frames) * (g_frame_ms / speed);
                    deadline_frames = 0;
                    speed = want_speed;
                }
                double now = Now();
                // BOF3X_FPS_LOG (tooling): a line for the pass just ended when it
                // took over a period and a half, or its draw or its logic over
                // half a period (the in-between is due half a period after the
                // present). Frame_Counter is the one its logic ran at, as
                // BOF3X_DATLOG logs it.
                if (g_fps_log) {
                    const std::int64_t q = static_cast<std::int64_t>(bof3::os::Counter());
                    if (q_pass != 0) {
                        const double ms = 1000.0 / static_cast<double>(qpf);
                        const double period = g_frame_ms / speed;
                        const double pass_ms = static_cast<double>(q - q_pass) * ms;
                        const double draw_ms = static_cast<double>(pass_draw) * ms;
                        const double logic_ms = static_cast<double>(pass_logic) * ms;
                        if (pass_ms > period * 1.5 || draw_ms > period * 0.5 || logic_ms > period * 0.5)
                            bof3::Log("hitch       Frame_Counter %u: pass %.1f ms, draw %.1f ms, logic %.1f ms",
                                      static_cast<std::uint32_t>(Frame_Counter - 1), pass_ms, draw_ms, logic_ms);
                        // BOF3X_FPS_LOG=2: every pass. t is the pass's start, ms from
                        // the first; shown and mid are when it presented its frame
                        // and its in-between, ms into the pass, -1 for none; wait is
                        // the whole wait for the deadline, tick its longest
                        // Sound_Tick, midms the in-between's build and present.
                        // What is left of the pass is the message step, the
                        // function keys and the calls after the logic.
                        if (g_frame_log)
                            bof3::Log("frame       fc %u t %.2f pass %.2f draw %.2f logic %.2f shown %.2f mid %.2f wait %.2f tick %.2f "
                                      "midms %.2f",
                                      static_cast<std::uint32_t>(Frame_Counter - 1), static_cast<double>(q_pass - q_first) * ms, pass_ms,
                                      draw_ms, logic_ms, q_present ? static_cast<double>(q_present - q_pass) * ms : -1.0,
                                      q_mid ? static_cast<double>(q_mid - q_pass) * ms : -1.0, static_cast<double>(pass_wait) * ms,
                                      static_cast<double>(pass_tick) * ms, static_cast<double>(pass_mid) * ms);
                    }
                    if (q_first == 0) q_first = q;
                    q_pass = q;
                    pass_draw = pass_logic = 0;
                    q_present = q_mid = 0;
                    pass_wait = pass_tick = pass_mid = 0;
                }
                double deadline = deadline_base + static_cast<double>(deadline_frames) * (g_frame_ms / speed);
                // DIV-0034: the debt clamp.
                if (now - deadline > kMaxDebtMs) {
                    bof3::Log("DIV-0034    frame deadline %.0f ms behind at Frame_Counter %u: restarted",
                              now - deadline, static_cast<std::uint32_t>(Frame_Counter));
                    deadline_base = now + kFirstFrameMs;
                    deadline_frames = 0;
                    deadline = deadline_base;
                }
                // A late frame is not drawn - except one a scripted shot is
                // about to save, so a capture is the same frame at any speed,
                // and every frame of a state-hashed run, so the memory the
                // draw side writes follows the tick and not the machine's
                // load (statehash.h StateHash_On; known-defects D420).
                bool in_between_due = false;   // PROTOTYPE (render/interp.h)
                bool shown_this_pass = false;
                const bool made_late = g_late_every != 0 && !Game_Paused &&
                                       static_cast<unsigned>(Frame_Counter) % g_late_every == g_late_every - 1;
                if ((now < deadline && !made_late) || bof3::InputScript_ShotPending() || bof3::StateHash_On()) {
                    if (g_fps_log) q0 = static_cast<std::int64_t>(bof3::os::Counter());
                    unsigned char* env = Gfx_CurrentEnv;
                    const unsigned presents = render::PresentCount();
                    Gpu_PutDispEnv(env);
                    // DIV-0237: a pass that draws shows the frame that waits.
                    // Gpu_PutDispEnv presents only when the display buffer is
                    // not the one last put, and the buffers swap every pass,
                    // drawn or not: after an odd count of late passes the
                    // next pass put the same buffer, showed nothing, and
                    // recorded its frame on top of the waiting one, and the
                    // pass after that showed the two together (known-defects
                    // D426). The present is Capcom's own, called as
                    // Gpu_PutDispEnv calls it, before the draw environment is
                    // put.
                    if (drawn_once && render::PresentCount() == presents) {
                        Gfx_Present();
                        if (g_late_log) bof3::Log("DIV-0237    Frame_Counter %u: presented after a late frame",
                                                  static_cast<unsigned>(Frame_Counter));
                    }
                    drawn_once = true;
                    // The in-between is the frame recorded below halfway back
                    // to the one this present shows, so that one must be the
                    // frame of the pass before: none on the pass after a late
                    // one, whose present shows a frame two steps back. An
                    // in-between built there, on the two frames the original
                    // left in the list, had holes across the sea (bridgeWalk,
                    // 21:9) and took so long that the next pass was late too
                    // (docs/frame-interpolation.md section 6, item 18).
                    const bool shown = render::PresentCount() != presents;
                    if (g_frame_log && shown) q_present = static_cast<std::int64_t>(bof3::os::Counter());
                    in_between_due = speed == 1 && !Game_Paused && !bof3::InputScript_ShotPending();
                    if (in_between_due && !(shown && shown_last_pass)) {
                        in_between_due = false;
                        render::NoInBetween("late");
                    }
                    shown_this_pass = shown;
                    InterpDump(L"real");   // PROTOTYPE
                    Gpu_PutDrawEnv(env + 0x14);
                    Gfx_FlushDirtyStrip();
                    Gfx_FlushUploadQueue();
                    Gfx_DrawOTag(reinterpret_cast<std::uint32_t*>(env + 0x8C));
                    if (Overlay_Frames != 0) {
                        Overlay(Overlay_Text);
                        Overlay_Frames -= 1;
                    } else if (Fps_Shown) {
                        Overlay(fps);
                    }
                    ++frames_drawn;
                    if (g_fps_log) {
                        q1 = static_cast<std::int64_t>(bof3::os::Counter());
                        draw_ticks += q1 - q0;
                        pass_draw = q1 - q0;
                    }
                    // DIV-0095: the exe host's icon, once the VRAM shadow holds
                    // its sheet; on this thread, which owns the window, and on
                    // the pump's stack (D444: AppKit's icon call went past the
                    // loop's room on a Mac, docs/macos-round.md "Wave M2 as run").
                    pump_stack::On([hwnd] { bof3::ExeIcon_Frame(hwnd); });
                }
                // The wait: Sound_Tick on every spin, at least once a frame.
                const std::int64_t q_wait = g_frame_log ? static_cast<std::int64_t>(bof3::os::Counter()) : 0;
                for (;;) {
                    if (g_frame_log) {
                        const std::int64_t a = static_cast<std::int64_t>(bof3::os::Counter());
                        Sound_Tick();
                        pass_tick = std::max<std::int64_t>(pass_tick, static_cast<std::int64_t>(bof3::os::Counter()) - a);
                    } else {
                        Sound_Tick();
                    }
                    now = Now();
                    // PROTOTYPE (render/interp.h): half a period after the present, the
                    // frame just recorded halfway back to the one on screen.
                    if (in_between_due && !(now < deadline - g_frame_ms / 2)) {
                        in_between_due = false;
                        const unsigned mids = render::InBetweenCount();
                        const std::int64_t a = g_frame_log ? static_cast<std::int64_t>(bof3::os::Counter()) : 0;
                        render::PresentInBetween();
                        if (g_frame_log) {
                            const std::int64_t b = static_cast<std::int64_t>(bof3::os::Counter());
                            pass_mid = b - a;
                            if (render::InBetweenCount() != mids) q_mid = b;
                        }
                        InterpDump(L"mid");
                    }
                    if (!(now < deadline)) break;
                }
                if (g_frame_log) pass_wait = static_cast<std::int64_t>(bof3::os::Counter()) - q_wait;
                if (last_tick - last_fps_tick > 1000) {
                    last_fps_tick = last_tick;
                    Crt_sprintf(fps, StrWinMain(::bof3::Img(kStrFrameRate.v)), frames_drawn);
                    if (g_fps_log) {
                        const double ms = 1000.0 / static_cast<double>(qpf);
                        const std::uint32_t logic = static_cast<std::uint32_t>(Frame_Counter - logic_at_fps_tick);
                        bof3::Log("fps         %d drawn, %u logic, speed x%d; draw %.2f ms each, logic %.2f ms each", frames_drawn,
                                  logic, speed, frames_drawn ? static_cast<double>(draw_ticks) * ms / frames_drawn : 0.0,
                                  logic ? static_cast<double>(logic_ticks) * ms / logic : 0.0);
                        draw_ticks = logic_ticks = 0;
                    }
                    logic_at_fps_tick = Frame_Counter;
                    frames_drawn = 0;
                }
                // DIV-0047: one more frame of the period. The original added
                // 33.334 to the float at 0x6BC628 and held it under 2^32
                // (0x4FCF0F..0x4FCF3A); that float is not written here.
                ++deadline_frames;
                shown_last_pass = shown_this_pass;
                Gfx_BufferIndex ^= 1;
                unsigned char* env = Wide(unsigned char*, ::bof3::Img(kEnvBase.v) + Gfx_BufferIndex * kEnvStride);
                Gfx_CurrentEnv = env;
                Gpu_ClearOTagR(reinterpret_cast<std::uint32_t*>(env + 0x70), 8);
                Gfx_BeginFrame();
                SpriteCell_Reset();
                if (g_fps_log) q2 = static_cast<std::int64_t>(bof3::os::Counter());
                task_guard::BeforeTasks();   // BOF3X_TASKGUARD, diagnostic only: what the loop's calls did to the arena
                if (!Game_Paused) {
                    // Through the original's entry, not straight to ours: the
                    // call tracer counts a frame as an arrival at 0x5A98A0,
                    // whose first five bytes jmp to our Task_RunAll (or, under
                    // BOF3X_ORIGINAL, are Capcom's). docs/task_sched.md section 5.
                    bof3::orig::Task_RunAll();
                    if (win_main::g_pad_reset) PadReset_Frame();
                } else if (bof3::QuickMenu_Frame()) {
                    // F5's quick menu (draft D) in place of the pause lines.
                } else {
                    // two 4-byte slots each (Slot32, common/slot32.h): the stride is the image's on every width
                    const ::bof3::Slot32<const unsigned char>* lines = (Title_LogoState == 0 && Title_Fade == 0) ? Pause_LinesGame : Pause_LinesTitle;
                    // DIV-0038: the English lines are centred on their width
                    Text_DrawAt(PauseText_X(lines[0], 100), 100, 0, 100, lines[0]);
                    Text_DrawAt(PauseText_X(lines[1], 0x70), 0x80, 0, 100, lines[1]);
                }
                bof3::orig::Gfx_LinkOTags();
                if (g_fps_log) {
                    q1 = static_cast<std::int64_t>(bof3::os::Counter());
                    logic_ticks += q1 - q2;
                    pass_logic = q1 - q2;
                }
                Frame_Counter += 1;
                // The quicksave point (docs/quicksave.md 2): every task is
                // suspended on its slice and this frame's logic and lists are
                // done; the next iteration draws what the span then holds.
                bof3::Snapshot_Pending();
                bof3::QuickMenu_AfterPoint();   // F5's menu: a load it asked ran, or stays open refused
                bof3::Achievements_Frame();     // IDEAS I76: once a pass, paused or not (the library's channel)
                bof3::Notice_Frame();           // achievements-round.md D-1: the notice queue's times, in real time (log only)
                task_census::Frame();           // BOF3X_TASKCENSUS, diagnostic only: reads the task records and slices
                task_guard::AfterFrame();       // BOF3X_TASKGUARD, diagnostic only: keeps the tasks' stacks, paints the room
            }
        }
    }
    bof3::Log("WinMain: loop left, tearing down");
    Display_Teardown(hwnd);
    bof3::Log("WinMain: display down");
    game_window::Destroy();   // the SDL window, after the swap chain on it; nothing on the Win32 path
    Sound_Shutdown();
    bof3::Log("WinMain: sound down");
    DInput_Shutdown();
    bof3::Log("WinMain: input down, returning");
    return 1;
}

// original 0x4FD030; sole caller WinMain (0x4FCBFE; ours since) before the window.
// The original's frame - 0x3C bytes, edi and esi saved under it - laid out
// here so that what Cfg_SetKeyTable copies past the frame is what it was:
// the return address and the caller's bytes above it. A pair by width
// (docs/x64-asm-policy.md 8 unit 7), not C++: the shell fuzz compares the
// frame and everything above it, which a compiler-placed local cannot
// reproduce. The x86_64 half lays a 0x3C-byte frame above the 32 bytes of
// home space the callee may write (rsp+0x20..+0x5C of a 0x68-byte frame,
// which keeps rsp at 0 mod 16 for the call); the bytes the copy runs past
// are then this frame's pad, the return address and the caller's, as on
// i686 - and with DIV-0078's own table on, as it is after Shell_Inject, the
// copy never leaves the table.
extern "C" __attribute__((naked)) void __cdecl Cfg_Load(void) {
#if defined(__i386__)
    asm("subl $0x3C, %esp\n\t"
        "pushl %edi\n\t"
        "pushl %esi\n\t"
        "leal 8(%esp), %eax\n\t"
        "pushl %eax\n\t"
        "call " BOF3_SYM(Shell_CfgLoadFrame) "\n\t"
        "addl $4, %esp\n\t"
        "popl %esi\n\t"
        "popl %edi\n\t"
        "addl $0x3C, %esp\n\t"
        "ret");
#elif defined(__x86_64__)
    asm("subq $0x68, %rsp\n\t"
        "leaq 0x20(%rsp), %rcx\n\t"
        "call " BOF3_SYM(Shell_CfgLoadFrame) "\n\t"
        "addq $0x68, %rsp\n\t"
        "ret");
#elif defined(__aarch64__)
    asm(BOF3_A64_CFG_FRAME(Shell_CfgLoadFrame));   // game/register_entry_aarch64.h: the frame at sp, lr at frame + 0x48
#else
#error "Cfg_Load: no frame for this architecture"
#endif
}

// original 0x4FD110; sole caller WinMain after Display_Setup. The GTE's
// geometry, the pad devices, the sound set-up, the two double-buffer blocks
// (block 0 draws at y 0 and shows y 240, block 1 the other way round), buffer
// 0 current, the frame begun, the quit flag down - and then a jmp, not a call,
// to Task_SetStackBase, so that the task stacks hang from the stack pointer
// this was entered with: the body runs as a call, and the jump is made from
// here - a C++ tail call since the 64-bit build round (docs/x64-asm-policy.md
// 8 unit 7), which on i686 is the same `call; jmp *%eax` as the asm it
// replaces (codegen_same.py: 0 differ) and on x86-64 the same shape for
// rsp; musttail refuses to compile where the jump would not be one.
extern "C" void __cdecl Game_Init(void) {
    using Tail = void (__cdecl*)();
    const Tail tail = reinterpret_cast<Tail>(Shell_GameInitBody());
    [[clang::musttail]] return tail();
}

// original 0x4FD200; Game_Init's, once for each block. The block's ordering
// table cleared (ClearOTagR, eight slots at +0x70), then its DRAWENV's isbg
// byte (+0x2C) 1 and clear colour (+0x2D..+0x2F) black. The eax the original
// leaves (Gpu_ClearOTagR's, al 0) is not read by its caller.
extern "C" void __cdecl Gfx_InitBufferBlock(unsigned char* block) {
    shell::g.clear_otag_r(reinterpret_cast<std::uint32_t*>(block + kBlockOt), kOtSlots);
    block[0x2C] = 1;
    block[0x2D] = 0;
    block[0x2E] = 0;
    block[0x2F] = 0;
}

// original 0x4FD230. Called by WinMain once per logic frame, just before the
// tasks run: aims the packet pool, the ordering-table pointers and the frame
// nodes at this frame's half of the double buffer, and rewinds the unpack
// scratch.
extern "C" void __cdecl Gfx_BeginFrame(void) {
    // DIV-0004. The upload queue is drained only in WinMain's rendered-frame
    // branch, and nothing bounds it. On a rendered pass it is empty by now. On
    // an unrendered one - the catch-up after the window was unfocused or its
    // title bar held - the original leaves it to grow, and the flush that
    // eventually comes unpacks past the end of the scratch buffer into the
    // draw structures. So an unrendered frame drains it here instead: same
    // uploads, same order, before the next frame's logic as always, and
    // before the rewind below so the unpackers see the pointer they expect.
    if (Gfx_UploadQueueCount != 0) {
        BOF3_LOG_FIRST_CALL("DIV-0004: %u uploads left by an unrendered frame, draining",
                            Gfx_UploadQueueCount);
        Gfx_FlushUploadQueue();
    }

    const std::uint32_t b = Gfx_BufferIndex;

    Gfx_PacketNext = Gfx_PacketPools + (b << 16);
    // The in-between's (interp_ident.h): this pool's primitives are no longer the figures they were.
    {
        unsigned char* const pool = Gfx_PacketNext;
        render::interp::ForgetPrims(Low32(pool), Low32(pool) + 0x10000u);
    }

    std::uint32_t* head = Gfx_OtHeads + ((b << 5) >> 2);
    for (unsigned k = 0; k < Gfx_OtPointers_count; ++k) Gfx_OtPointers[k] = head + k;

    // The walk starts 8 bytes into the block per buffer, not one record: the
    // two buffers' records interleave. As the original has it.
    auto* node = reinterpret_cast<std::uint32_t*>(
        reinterpret_cast<std::uint8_t*>(&Gfx_FrameNodes) + b * 8);
    for (int n = 0x38; n != 0; --n) {
        node[0] = 0;
        node[1] = Low32(node);
        node = reinterpret_cast<std::uint32_t*>(reinterpret_cast<std::uint8_t*>(node) + 0x30);
    }

    Gfx_UnpackNext = Gfx_UnpackScratch;
}

// original 0x4FD290; WinMain once a frame, after the frame's logic. For slot
// i of 8: Gpu_AddPrim(the current block's slot i, the list head Gfx_OtHeads[
// Gfx_BufferIndex * 8 + i], Gfx_OtPointers[i]) - the head spliced onto the
// table, the table's old link stored where the frame's packets of that slot
// end. Gfx_OtPointers[i], the buffer index (a byte) and Gfx_CurrentEnv are all
// read afresh each pass, after the call before.
extern "C" void __cdecl Gfx_LinkOTags(void) {
    for (U i = 0; i < kOtSlots; ++i) {
        const U link = Long(::bof3::Img(kGfxOtPointers.v) + 4 * i);
        const U buffer = Gfx_BufferIndex;
        const U block = Addr(Gfx_CurrentEnv);
        shell::g.add_prim(Longs(block + kBlockOt + 4 * i), Longs(::bof3::Img(Gfx_OtHeads_addr) + (i + buffer * 8) * 4), Longs(link));
    }
}

// original 0x4FD2E0 (hidden in Gfx_LinkOTags' recorded extent): Cond_ByteFE 1:
// the step word +0x2E 0 and the gradient (0x40, 0x5A, 0xFF); 2: the step up
// one below 0xBF (signed), the gradient (c + 0x40, 0x5A, max(0xFF - 2c, 0))
// and a tail jump to the glow; else nothing.
extern "C" void __cdecl EffectKind18_01_Sunset(void) {
    const unsigned fe = Cond_ByteFE;
    if (fe == 1) {
        rv::Store<std::uint32_t>(rv::As<records::EffectWork>(S())->work_2e, 0);
        SH_CALL(Gfx_DrawSkyGradient)(0x40, 0x5A, 0xFF);
        return;
    }
    if (fe != 2) return;
    unsigned char* s = S();
    const std::int32_t step = static_cast<std::int32_t>(static_cast<std::int16_t>(rv::As<records::EffectWork>(s)->work_2e));
    if (step < 0xBF) {
        rv::Store<std::uint32_t>(rv::As<records::EffectWork>(s)->work_2e, static_cast<U>(step + 1));
        s = S();
    }
    const std::int32_t c = static_cast<std::int32_t>(static_cast<std::int16_t>(rv::As<records::EffectWork>(s)->work_2e));
    std::int32_t b = 0xFF - 2 * c;
    if (b <= 0) b = 0;
    SH_CALL(Gfx_DrawSkyGradient)(static_cast<unsigned>(c + 0x40), 0x5A, static_cast<unsigned>(b));
    SH_CALL(Gfx_DrawSunsetGlow)();
}

// original 0x4FD350 (read 2026-09-30): the screen-wide gradient of a colour
// over black - Gpu_SetDrawMode(Gfx_PacketNext, 0, 1, 0x95, 0) committed (7,
// 0xC), then a POLY_G4 at the new cursor: (0, 0)..(319, 239) as floats, the
// three argument bytes at the top corners, black at the bottom ones, the
// semi-transparency left as Gpu_SetPolyG4 set it; committed (7, 0x44). Its
// caller (EffectKind18_01_Sunset 0x4FD2E0, effect_5a.cpp) steps the colour from (0x40, 0x5A, 0xFF) toward
// (0x40 + 0x17E, ...) as a word at 0x937F88 + 0x2E climbs to 0xBF: the sunset
// of area 23's cutscene. DIV-0041: under a wide picture the corners are
// (-53, 0)..(372, 239) - the same rule as AreaMap_DrawBackdrop above, and
// the fuzz (before Widescreen_Inject) compares the original's. It also notes
// the frame (WideSky_NoteEffectSky, widescreen.h) for AreaMap_DrawBackdrop.
extern "C" void __cdecl Gfx_DrawSkyGradient(unsigned r, unsigned g_, unsigned b) {
    WideSky_NoteEffectSky();   // DIV-0041 (D284): the area's backdrop stays under this sky
    area_backdrop::g.draw_mode(Gfx_PacketNext, 0, 1, 0x95, 0);
    area_backdrop::g.commit(7, 0xC);
    unsigned char* const quad = Gfx_PacketNext;
    area_backdrop::g.set_poly_g4(quad);
    const float wide = static_cast<float>(Widescreen_Live());
    const float left = 0.0f - wide;   // not -wide: -0.0f when wide is 0
    const float right = 319.0f + wide;
    SetFloat(quad + 0x2C, 239.0f);
    SetFloat(quad + 0x3C, 239.0f);
    quad[0x14] = quad[4] = static_cast<unsigned char>(r);
    quad[0x15] = quad[5] = static_cast<unsigned char>(g_);
    SetFloat(quad + 0x8, left);
    SetDword(quad + 0xC, 0);
    SetFloat(quad + 0x18, right);
    SetDword(quad + 0x1C, 0);
    SetFloat(quad + 0x28, left);
    SetFloat(quad + 0x38, right);
    quad[0x16] = quad[6] = static_cast<unsigned char>(b);
    quad[0x34] = quad[0x24] = 0;
    quad[0x35] = quad[0x25] = 0;
    quad[0x36] = quad[0x26] = 0;
    area_backdrop::g.commit(7, 0x44);
}

// original 0x4FD3E0 (read 2026-09-30): the sunset's glow over the sky above -
// Gpu_SetDrawMode(Gfx_PacketNext, 0, 0, 0xB5, 0) committed (3, 0xC), then a
// POLY_F4 at the new cursor, semi-transparent (Gpu_SetSemiTrans 1), (0, 0)..
// (320, 240) as floats, red = Sprite_Current's word +0x2E / 8 (a signed
// division: the step the caller of Gfx_DrawSkyGradient climbs to 0xBF),
// green and blue 0; committed (3, 0x38). Caller EffectKind18_01_Sunset 0x4FD2E0.
// DIV-0041: (-53, 0)..(373, 240) under a wide picture, the fuzz (before
// Widescreen_Inject) comparing the original's.
extern "C" void __cdecl Gfx_DrawSunsetGlow(void) {
    area_backdrop::g.draw_mode(Gfx_PacketNext, 0, 0, 0xB5, 0);
    area_backdrop::g.commit(3, 0xC);
    unsigned char* const quad = Gfx_PacketNext;
    area_backdrop::g.set_poly_f4(quad);
    area_backdrop::g.set_semi(quad, 1);
    const float wide = static_cast<float>(Widescreen_Live());
    const float left = 0.0f - wide;   // not -wide: -0.0f when wide is 0
    const float right = 320.0f + wide;
    SetFloat(quad + 0x8, left);
    SetDword(quad + 0xC, 0);
    SetFloat(quad + 0x14, right);
    SetDword(quad + 0x18, 0);
    SetFloat(quad + 0x20, left);
    SetFloat(quad + 0x24, 240.0f);
    SetFloat(quad + 0x2C, right);
    SetFloat(quad + 0x30, 240.0f);
    std::int16_t step;
    std::memcpy(&step, Sprite_Current + 0x2E, sizeof step);
    quad[5] = 0;
    quad[6] = 0;
    quad[4] = static_cast<unsigned char>(static_cast<int>(step) / 8);   // cdq / and 7 / sar 3: toward zero
    area_backdrop::g.commit(3, 0x38);
}

void Magic080_Inject() {
    BOF3_INJECT(Magic080_Task);
    BOF3_INJECT(Magic080_Start);
    BOF3_INJECT(Magic080_Run);
    BOF3_INJECT(Magic080_DrawText);
    BOF3_INJECT(Magic080_DrawGlyphs);
    BOF3_INJECT(Input_Latch);
    BOF3_INJECT(Game_WndProc);
    BOF3_INJECT(Cursor_Sync);
    BOF3_INJECT(Game_WinMain);
    BOF3_INJECT(Cfg_Load);
    BOF3_INJECT(Game_Init);
    BOF3_INJECT(Gfx_InitBufferBlock);
    BOF3_INJECT(Gfx_BeginFrame);
    BOF3_INJECT(Gfx_LinkOTags);
    BOF3_INJECT(EffectKind18_01_Sunset);
    BOF3_INJECT(Gfx_DrawSkyGradient);
    BOF3_INJECT(Gfx_DrawSunsetGlow);
}
