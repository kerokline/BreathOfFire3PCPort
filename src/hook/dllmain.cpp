// Windows-only by design (docs/linux-round.md, LB1): it is the DLL entry point.
// bof3x.dll entry point, in either host (hook/host.h).
//
// Hosted: loaded into BOF3.exe by bof3x-launcher --host bof3 while the
// process is still suspended, so everything here runs before the game's entry
// point 0x5BA057 and no game thread can be inside a function we patch.
//
// The exe host: imported by bof3x.exe. DllMain only opens the log and tells
// the hosts apart; the start-up runs in Engine_Main (exe_host.cpp), which the
// executable's entry calls on the main thread once the loader is done - not
// under the loader lock (docs/state3-design.md section 4).
//
// Order: the log first (Fatal writes to it), the image check before anything
// that trusts an address, and the tracer after InjectAll, which it needs to
// know what is owned (calltrace.h). The state hash reads .data on both sides
// of InjectAll (statehash.h): its pointer slots before any of ours has
// written there. BOF3X_SELFTEST_ONLY ends the
// process after the injects, and Fatal skips its message box.
#include <windows.h>

#include <cwchar>
#include <string>

#include "hook/calltrace.h"
#include "hook/crash.h"
#include "hook/detour.h"
#include "hook/exe_image.h"
#include "hook/gapwatch.h"
#include "hook/draw_order.h"
#include "hook/write_watch.h"
#include "hook/stp_census.h"
#include "hook/host.h"
#include "hook/inject_all.h"
#include "hook/input_script.h"
#include "hook/log.h"
#include "hook/stackwatch.h"
#include "hook/statehash.h"
#include "hook/wav_dump.h"
#include "audio/sound_sdl.h"
#include "game/platform/x87_word.h"
#include "os/module.h"
#include "version.gen.h"

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        bof3::LogOpen(module);
        bof3::Log("bof3x attached to process %lu", GetCurrentProcessId());
        // The build a log came from (docs/releases/README.md "Symbols"): the
        // release's binaries carry no debug information, so the log names the
        // build whose kept symbols name its addresses: the tag, and this
        // DLL's CodeView build id, which a strip keeps. Two builds of one tag
        // differ by it. `module` is the DLL's own base in either host, not
        // the executable that loaded it.
        {
            std::string build_id;
            const bool has = bof3::os::ModuleBuildId(module, &build_id);
            bof3::Log("build: %s, build id %s", BOF3X_VERSION_TAG, has ? build_id.c_str() : "none");
        }
        bof3::DetectHost();
        if (bof3::IsExeHost()) return TRUE;   // Engine_Main does the rest
        bof3::VerifyImage();
        bof3::ExeImage_Check();   // BOF3X_EXEIMAGE: before anything of ours writes .data
        bof3::Crash_Start(module);
        if (GetEnvironmentVariableA("BOF3X_INPUT", nullptr, 0) > 0 ||
            GetEnvironmentVariableA("BOF3X_SELFTEST_ONLY", nullptr, 0) > 0) {
            // An unattended run - a recipe or a headless self-test - marks itself
            // for tools/recipe_saves.py, which swaps slot 0 under such games but
            // never under the player's. The handle lives as long as the process.
            wchar_t name[64];
            std::swprintf(name, 64, L"Local\\bof3x_unattended_%lu", GetCurrentProcessId());
            CreateEventW(nullptr, TRUE, FALSE, name);
        }
        bof3::StateHash_BeforeInjects(module);   // BOF3X_STATEHASH: .data as the loader mapped it
        bof3::SoundSdl_Start();   // DIV-0201: the DirectSoundCreate slot, bound by the loader, to our Create (sound_sdl.h)
        bof3::InjectAll();
        bof3::StateHash_AfterInjects();
        bof3::StackWatch_Start();   // the main thread's stack and the x87 word; BOF3X_STACKWATCH
        if (GetEnvironmentVariableA("BOF3X_SELFTEST_ONLY", nullptr, 0) > 0) {
            // Every inject and start-up self-test has run; the game never starts.
#if defined(__i386__)
            bof3::x87::WordCheckEnd();   // BOF3X_X87CW's counts (x87_word.h)
#endif
            bof3::Log("self-test only: done, ending the process");
            bof3::LogClose();
            TerminateProcess(GetCurrentProcess(), 0);
        }
#if defined(__i386__)
        bof3::CallTrace_Start(module);
#endif
        bof3::WavDump_Start();   // BOF3X_WAV_DIR: before the latch is placed (wav_dump.h)
        bof3::InputScript_Start();
        bof3::GapWatch_Start(module);   // BOF3X_GAPWATCH: refused here, the exe host's alone (gapwatch.h)
        draw_order::Start();
        write_watch::Start();   // BOF3X_WRITEWATCH (write_watch.h)
        stp_census::Start();
    } else if (reason == DLL_PROCESS_DETACH) {
        bof3::Log("bof3x detaching");
        // Our streams are still open here: ExitProcess detaches this DLL
        // before the C runtime it loaded.
        bof3::InputScript_Stop();
        bof3::WavDump_Stop();
        bof3::StackWatch_Exit();
#if defined(__i386__)
        bof3::x87::WordCheckEnd();   // BOF3X_X87CW's counts (x87_word.h)
#endif
        bof3::LogClose();
    }
    return TRUE;
}
