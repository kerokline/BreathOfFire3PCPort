// live_look.h: the filter, the look and smooth motion changed during play.
#include "render/live_look.h"

#include <cstdint>
#include <cstring>

#include "hook/log.h"
#include "os/env.h"
#include "render/interp.h"
#include "render/render_shim.h"

namespace render::live {
namespace {

// Set by Started: one of our backends is up, on this thread.
bool g_up;
std::uint32_t g_thread;

// What the setters chose. In effect from the next FrameBoundary.
bool g_point, g_satpixie, g_interp;
bool g_pending;   // a choice made since the last boundary

// What the backends draw with now (the last boundary's).
bool g_point_now, g_satpixie_now;

const char* const kNotUp = "set in the launcher";   // 19 characters: the menu draws it after "Disabled: "

Look LookOf(bool point, bool satpixie) { return satpixie ? Look::kCrt : point ? Look::kPsx : Look::kPc; }

const char* LookName(Look look) {
    switch (look) {
    case Look::kPc: return "PC: the linear filter, clean present";
    case Look::kPsx: return "PSX: the point filter, clean present";
    case Look::kCrt: return "CRT: the point filter, the SatPixie present";
    }
    bof3::Fatal("live look: look %d is not one of PC (0), PSX (1), CRT (2)", static_cast<int>(look));
}

// Before a backend is up the start's own readers have not run (or never
// will, under Capcom's renderer), so the variables are read here without
// their Fatal: an answer for the menu, and nothing is set by it.
bool EnvIs(const char* name, const char* value) {
    char text[16];
    const std::uint32_t n = bof3::os::GetEnv(name, text, sizeof text);
    return n > 0 && n < sizeof text && std::strcmp(text, value) == 0;
}

void OnGameThread(const char* what) {
    if (bof3::os::ThreadId() != g_thread)
        bof3::Fatal("live look: %s on thread %u, not the game's (%u)", what, bof3::os::ThreadId(), g_thread);
}

}  // namespace

Look LookNow() {
    if (!g_up) return LookOf(EnvIs("BOF3X_FILTER", "point"), EnvIs("BOF3X_PRESENT", "satpixie"));
    return LookOf(g_point, g_satpixie);
}

const char* LookRefused(Look look) {
    if (look != Look::kPc && look != Look::kPsx && look != Look::kCrt)
        bof3::Fatal("live look: look %d is not one of PC (0), PSX (1), CRT (2)", static_cast<int>(look));
    return g_up ? nullptr : kNotUp;
}

void SetLook(Look look) {
    if (const char* why = LookRefused(look)) bof3::Fatal("live look: SetLook(%s) refused: %s", LookName(look), why);
    OnGameThread("SetLook");
    const bool point = look != Look::kPc, satpixie = look == Look::kCrt;
    if (point == g_point && satpixie == g_satpixie) return;
    g_point = point;
    g_satpixie = satpixie;
    g_pending = true;
    bof3::Log("look        %s (DIV-0012, DIV-0043; set during play, from the next frame)", LookName(look));
}

bool InterpNow() { return g_up ? g_interp : interp::On(); }

const char* InterpRefused() { return g_up ? nullptr : kNotUp; }

void SetInterp(bool on) {
    if (const char* why = InterpRefused()) bof3::Fatal("live look: SetInterp(%s) refused: %s", on ? "on" : "off", why);
    OnGameThread("SetInterp");
    if (on == g_interp) return;
    g_interp = on;
    g_pending = true;
    bof3::Log("interp      smooth motion %s (DIV-0230; set during play, from the next frame)", on ? "on" : "off");
}

void Started(bool point_filter, bool satpixie) {
    if (g_up) bof3::Fatal("live look: a second backend started");
    g_up = true;
    g_thread = bof3::os::ThreadId();
    g_point = g_point_now = point_filter;
    g_satpixie = g_satpixie_now = satpixie;
    g_interp = interp::On();
    g_pending = false;
}

void FrameBoundary() {
    if (!g_pending) return;
    OnGameThread("the frame boundary");
    g_pending = false;
    // The draws recorded from here on (render_shim.h PipeState; the far
    // edge's rule reads it too, d3d.cpp QuadFarEdge), and the present's.
    CurrentState().point_filter = g_point;
    g_point_now = g_point;
    g_satpixie_now = g_satpixie;
    if (g_interp != interp::On()) interp::SetOn(g_interp);
}

bool PresentPointFilter() { return g_point_now; }
bool PresentSatpixie() { return g_satpixie_now; }

bool SetupPointFilter(bool from_env) { return g_up ? g_point_now : from_env; }

}  // namespace render::live
