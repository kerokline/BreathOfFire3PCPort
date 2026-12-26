// DIVERGENCE DIV-0258 (config_pages.h; docs/config-pages.md): the model of
// the Config screen's two pages of ours. No draw and no input here: title.cpp
// has both.
#include "game/config_pages.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "bof3/symbols.gen.h"
#include "game/achievements/achievements.h"
#include "game/battle_actions.h"
#include "game/cheats.h"
#include "game/lang_layout.h"
#include "game/msgbox.h"
#include "game/widescreen.h"
#include "hook/detour.h"
#include "hook/log.h"
#include "os/os.h"
#include "render/live_look.h"

#if defined(__ANDROID__) || defined(__APPLE__)
#include "common/home.h"
#endif

namespace config_pages {

namespace {

std::uint8_t g_on = 0;   // ConfigPages (Arm)
Where g_where = Where::kPlay;
Page g_page = Page::kConfig;

// The settings changed since the screen opened, as bof3x.ini's lines.
std::vector<std::pair<std::string, std::string>> g_changed;

void Changed(const char* key, const std::string& value) {
    for (auto& kv : g_changed)
        if (kv.first == key) {
            kv.second = value;
            return;
        }
    g_changed.emplace_back(key, value);
}

// --- the rows ------------------------------------------------------------------------------

enum class Kind : std::uint8_t { kInterp, kLook, kShape, kFastText, kAutoText, kBlueSkill, kExp, kZenny, kFaerie, kSteal, kLearn, kEnemyInfo };

constexpr Kind kQolRows[] = {Kind::kInterp, Kind::kLook, Kind::kShape, Kind::kFastText, Kind::kAutoText, Kind::kBlueSkill};
constexpr Kind kCheatRows[] = {Kind::kExp, Kind::kZenny, Kind::kFaerie, Kind::kSteal, Kind::kLearn, Kind::kEnemyInfo};

// The choices' centres, from the options' left edge: the US disc's own, as
// docs/config-screen.md section 3 has them (two, three and four choices).
constexpr int kX2[4] = {38, 102, 0, 0};
constexpr int kX3[4] = {30, 66, 102, 0};
constexpr int kXScroll = 66;   // the middle of the choices' column
// Auto Text's four words: even gaps between them, which the four above do not
// leave ("Med" with no full stop, for the same room).
constexpr int kXAuto[4] = {14, 48, 82, 114};

constexpr std::uint32_t kMultiplierMost = 10;   // the launcher's sliders: every number 0..10

const char* const kOffOn[2] = {"Off", "On"};
const char* const kLooks[3] = {"PC", "PSX", "CRT"};
const char* const kAutoSpeeds[4] = {"Off", "Slow", "Med", "Fast"};   // by msgbox::AutoText
const char* const kNumbers[kMultiplierMost + 1] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10"};
// The picture's shapes from the narrowest, each with its BOF3X_WIDE number.
constexpr unsigned kShapes = 4;
const char* const kShapeNames[kShapes] = {"4:3", "16:10", "16:9", "21:9"};
constexpr unsigned kShapeModes[kShapes] = {0, 3, 1, 2};
int ShapeIndex(unsigned mode) {
    for (unsigned i = 0; i < kShapes; ++i)
        if (kShapeModes[i] == mode) return static_cast<int>(i);
    bof3::Fatal("config_pages: picture shape %u", mode);
}

constexpr const char* kRankedShort = "Disabled: Ranked";
constexpr const char* kRankedBanner = "Ranked play is protected.";

bool IsCheat(Kind k) { return k >= Kind::kExp; }

Cheat CheatOf(Kind k) {
    switch (k) {
    case Kind::kExp: return Cheat::Exp;
    case Kind::kZenny: return Cheat::Zenny;
    case Kind::kFaerie: return Cheat::Faerie;
    case Kind::kSteal: return Cheat::Steal;
    case Kind::kLearn: return Cheat::Learn;
    case Kind::kEnemyInfo: return Cheat::EnemyInfo;
    default: bof3::Fatal("config_pages: row kind %u is no cheat", static_cast<unsigned>(k));
    }
}

// Why the row cannot change, as the row's words and the banner's line; false
// when it can. `banner` holds a line made here.
bool Disabled(Kind k, const char** words, const char** banner) {
    static char line[48];
    if (IsCheat(k) || k == Kind::kBlueSkill) {
        // DIV-0255: with the launcher's Protect ranked play box on, no cheat
        // and no extra that changes play; it sends none, and neither do we.
        if (bof3::Achievements_RankedLocked()) {
            *words = kRankedShort;
            *banner = kRankedBanner;
            return true;
        }
    }
    if (IsCheat(k)) {
        if (const char* why = Cheats_Refused(CheatOf(k))) {
            const bool mod = k == Kind::kLearn && Cheats_Value(Cheat::Learn) != 0 && std::strstr(why, "mod") != nullptr;
            *words = mod ? "Disabled: Mod" : "Disabled";
            *banner = mod ? "A mod sets this option." : "Not available in this start.";
            return true;
        }
        return false;
    }
    switch (k) {
    case Kind::kInterp:
        if (const char* why = render::live::InterpRefused()) {
            std::snprintf(line, sizeof line, "Disabled: %s", why);
            *words = "Disabled";
            *banner = line;
            return true;
        }
        return false;
    case Kind::kLook: {
        // Disabled when no other look can be taken.
        const render::live::Look now = render::live::LookNow();
        const char* why = nullptr;
        for (int i = 0; i < 3; ++i) {
            const auto look = static_cast<render::live::Look>(i);
            if (look == now) continue;
            const char* r = render::live::LookRefused(look);
            if (r == nullptr) return false;
            why = r;
        }
        std::snprintf(line, sizeof line, "Disabled: %s", why);
        *words = "Disabled";
        *banner = line;
        return true;
    }
    case Kind::kShape:
        if (const char* why = Widescreen_SetRefused()) {
            std::snprintf(line, sizeof line, "Disabled: %s", why);
            *words = "Disabled";
            *banner = line;
            return true;
        }
        return false;
    case Kind::kFastText:
        // DIV-0158's home is the printer: Capcom's would print as before.
        if (!bof3::IsEnabled(bof3::addr::MsgBox_StatePrint)) {
            *words = "Disabled";
            *banner = "Not available in this start.";
            return true;
        }
        return false;
    case Kind::kAutoText:
        if (!msgbox::AutoText_Ours()) {
            *words = "Disabled";
            *banner = "Not available in this start.";
            return true;
        }
        return false;
    case Kind::kBlueSkill:
        if (!bof3::IsEnabled(bof3::addr::BattleAction_AbilityCheck)) {
            *words = "Disabled";
            *banner = "Not available in this start.";
            return true;
        }
        return false;
    default: bof3::Fatal("config_pages: Disabled of row kind %u", static_cast<unsigned>(k));
    }
}

// The index of `value` among the four multipliers, or -1.
Row Describe(Kind k) {
    Row r{};
    const auto two = [&](const char* label, const char* banner, bool on) {
        r.label = label;
        r.banner = banner;
        r.count = 2;
        r.option[0] = kOffOn[0];
        r.option[1] = kOffOn[1];
        std::memcpy(r.x, kX2, sizeof r.x);
        r.chosen = on ? 1 : 0;
    };
    // The value in effect alone, between two arrows (the owner, 2026-12-24).
    const auto scroll = [&](const char* label, const char* banner, const char* value) {
        r.label = label;
        r.banner = banner;
        r.scroll = true;
        r.count = 1;
        r.option[0] = value;
        r.x[0] = kXScroll;
        r.chosen = 0;
    };
    const auto multiplier = [&](const char* label, const char* banner, std::uint32_t value) {
        if (value > kMultiplierMost) bof3::Fatal("config_pages: a multiplier of %u", value);
        scroll(label, banner, kNumbers[value]);
    };
    switch (k) {
    case Kind::kInterp: two("60 FPS", "Smooth motion: 60 frames a second", render::live::InterpNow()); break;
    case Kind::kLook:
        r.label = "Filter";
        r.banner = "Set the look of the picture";
        r.count = 3;
        for (int i = 0; i < 3; ++i) r.option[i] = kLooks[i];
        std::memcpy(r.x, kX3, sizeof r.x);
        r.chosen = static_cast<int>(render::live::LookNow());
        break;
    case Kind::kShape:
        scroll("Screen", "Set the shape of the picture", kShapeNames[ShapeIndex(Widescreen_Mode())]);
        break;
    case Kind::kFastText: two("Fast Text", "Med. as Fast. Fast shows a page.", msgbox::g_text_faster); break;
    case Kind::kAutoText:
        r.label = "Auto Text";
        r.banner = "Text goes on without a button";
        r.count = 4;
        for (int i = 0; i < 4; ++i) r.option[i] = kAutoSpeeds[i];
        std::memcpy(r.x, kXAuto, sizeof r.x);
        r.chosen = static_cast<int>(msgbox::g_auto_text);
        break;
    case Kind::kBlueSkill: two("Blue Skill", "Show a skill to learn in blue", battle_actions::g_unlearned_blue); break;
    case Kind::kExp: multiplier("EXP", "Multiply the EXP from battles", Cheats_Value(Cheat::Exp)); break;
    case Kind::kZenny: multiplier("Zenny", "Multiply the zenny from battles", Cheats_Value(Cheat::Zenny)); break;
    case Kind::kFaerie: multiplier("Faerie Spd", "Multiply the faerie village speed", Cheats_Value(Cheat::Faerie)); break;
    case Kind::kSteal: two("Perf.Steal", "A steal always succeeds", Cheats_Value(Cheat::Steal) != 0); break;
    case Kind::kLearn: two("Perf.Learn", "Examine always learns the skill", Cheats_Value(Cheat::Learn) != 0); break;
    case Kind::kEnemyInfo: two("Enemy Info", "Show each enemy's HP and stats", Cheats_Value(Cheat::EnemyInfo) != 0); break;
    default: bof3::Fatal("config_pages: Describe of row kind %u", static_cast<unsigned>(k));
    }
    const char* words = nullptr;
    const char* banner = nullptr;
    if (Disabled(k, &words, &banner)) {
        r.disabled = words;
        r.banner = banner;
    }
    return r;
}

const Kind* PageRows(Page page, unsigned* count) {
    switch (page) {
    case Page::kQol:
        *count = static_cast<unsigned>(std::size(kQolRows));
        return kQolRows;
    case Page::kCheat:
        *count = static_cast<unsigned>(std::size(kCheatRows));
        return kCheatRows;
    default:
        *count = 0;
        return nullptr;
    }
}

// --- the changes ---------------------------------------------------------------------------

void SetCheat(Cheat cheat, const char* key, std::uint32_t value, const std::string& ini) {
    Cheats_Set(cheat, value);
    Changed(key, ini);
    bof3::Achievements_CheatChanged();
}

void ApplyLook(render::live::Look look) {
    render::live::SetLook(look);
    // The launcher's two keys for its Look box (docs/launcher-settings.md 3).
    Changed("filter", look == render::live::Look::kPc ? "linear" : "point");
    Changed("screen", look == render::live::Look::kCrt ? "satpixie" : "clean");
}

// A multiplier's step: the next number in `dir`, 10 and 0 joined. `skip_one`:
// DIV-0245's mod is on, where the launcher's 1 means the mod's speed, so 1 is
// not a choice.
std::uint32_t StepMultiplier(std::uint32_t value, int dir, bool skip_one) {
    const auto next = [dir](std::uint32_t v) {
        return dir > 0 ? (v >= kMultiplierMost ? 0 : v + 1) : (v == 0 ? kMultiplierMost : v - 1);
    };
    const std::uint32_t v = next(value);
    return skip_one && v == 1 ? next(v) : v;
}

void SetShape(unsigned mode) {
    Widescreen_SetMode(mode);
    Changed("wide", std::to_string(mode));
}

void SetAutoText(msgbox::AutoText value) {
    msgbox::AutoText_Set(value);
    const char* const word = msgbox::kAutoTextWords[static_cast<int>(value)];
    bof3::Log("DIV-0265    auto text: %s (the options pages, DIV-0258)", word);
    Changed("auto_text", word);
    Changed("auto_text_speed", msgbox::kAutoTextWords[static_cast<int>(msgbox::AutoText_KeySpeed())]);
}

bool StepKind(Kind k, int dir) {
    const char* words = nullptr;
    const char* banner = nullptr;
    if (Disabled(k, &words, &banner)) return false;
    switch (k) {
    case Kind::kInterp: {
        const bool on = !render::live::InterpNow();
        render::live::SetInterp(on);
        Changed("interp", on ? "1" : "0");
        return true;
    }
    case Kind::kLook: {
        int i = static_cast<int>(render::live::LookNow());
        for (int tries = 0; tries < 2; ++tries) {
            i = (((i + (dir > 0 ? 1 : -1)) % 3) + 3) % 3;
            const auto look = static_cast<render::live::Look>(i);
            if (render::live::LookRefused(look) == nullptr) {
                ApplyLook(look);
                return true;
            }
        }
        return false;
    }
    case Kind::kShape:
        SetShape(kShapeModes[(static_cast<unsigned>(ShapeIndex(Widescreen_Mode())) + (dir > 0 ? 1 : kShapes - 1)) % kShapes]);
        return true;
    case Kind::kFastText:
        msgbox::g_text_faster = !msgbox::g_text_faster;
        bof3::Log("text speed: %s (the options pages, DIV-0258)",
                  msgbox::g_text_faster ? "Med. at Fast, Fast a page at once (DIV-0158)" : "the original's");
        Changed("text_speed", msgbox::g_text_faster ? "1" : "0");
        return true;
    case Kind::kAutoText:
        SetAutoText(static_cast<msgbox::AutoText>((static_cast<int>(msgbox::g_auto_text) + (dir > 0 ? 1 : 3)) % 4));
        return true;
    case Kind::kBlueSkill:
        battle_actions::g_unlearned_blue = !battle_actions::g_unlearned_blue;
        bof3::Log("DIV-0179    an enemy's skill the party can still learn: its name %s (the options pages, DIV-0258)",
                  battle_actions::g_unlearned_blue ? "in blue" : "as the original");
        Changed("unlearned_blue", battle_actions::g_unlearned_blue ? "1" : "0");
        bof3::Achievements_CheatChanged();   // it ends a ranked run, as a cheat does (DIV-0255)
        return true;
    case Kind::kExp: {
        const std::uint32_t v = StepMultiplier(Cheats_Value(Cheat::Exp), dir, false);
        SetCheat(Cheat::Exp, "cheat.exp", v, std::to_string(v));
        return true;
    }
    case Kind::kZenny: {
        const std::uint32_t v = StepMultiplier(Cheats_Value(Cheat::Zenny), dir, false);
        SetCheat(Cheat::Zenny, "cheat.zenny", v, std::to_string(v));
        return true;
    }
    case Kind::kFaerie: {
        const std::uint32_t v = StepMultiplier(Cheats_Value(Cheat::Faerie), dir, Cheats_FaerieModOn());
        SetCheat(Cheat::Faerie, "cheat.faerie", v, std::to_string(v));
        return true;
    }
    case Kind::kSteal: {
        const std::uint32_t v = Cheats_Value(Cheat::Steal) ? 0 : 1;
        SetCheat(Cheat::Steal, "cheat.steal", v, v ? "1" : "0");
        return true;
    }
    case Kind::kLearn: {
        const std::uint32_t v = Cheats_Value(Cheat::Learn) ? 0 : 1;
        SetCheat(Cheat::Learn, "cheat.learn", v, v ? "1" : "0");
        return true;
    }
    case Kind::kEnemyInfo: {
        const std::uint32_t v = Cheats_Value(Cheat::EnemyInfo) ? 0 : 1;
        SetCheat(Cheat::EnemyInfo, "cheat.enemy_info", v, v ? "1" : "0");
        return true;
    }
    default: bof3::Fatal("config_pages: Step of row kind %u", static_cast<unsigned>(k));
    }
}

// The launcher's default for the row (src/launcher/config.h): every cheat
// off and every multiplier 1, smooth motion off, the PC's look, the
// original's text speed and names.
bool DefaultKind(Kind k) {
    const char* words = nullptr;
    const char* banner = nullptr;
    if (Disabled(k, &words, &banner)) return false;
    switch (k) {
    case Kind::kInterp:
        if (!render::live::InterpNow()) return false;
        return StepKind(k, 1);
    case Kind::kLook:
        if (render::live::LookNow() == render::live::Look::kPc) return false;
        if (render::live::LookRefused(render::live::Look::kPc) != nullptr) return false;
        ApplyLook(render::live::Look::kPc);
        return true;
    case Kind::kShape:
        if (Widescreen_Mode() == 0) return false;
        SetShape(0);
        return true;
    case Kind::kFastText: return msgbox::g_text_faster ? StepKind(k, 1) : false;
    case Kind::kAutoText:
        if (msgbox::g_auto_text == msgbox::AutoText::kOff) return false;
        SetAutoText(msgbox::AutoText::kOff);
        return true;
    case Kind::kBlueSkill: return battle_actions::g_unlearned_blue ? StepKind(k, 1) : false;
    case Kind::kExp:
        if (Cheats_Value(Cheat::Exp) == 1) return false;
        SetCheat(Cheat::Exp, "cheat.exp", 1, "1");
        return true;
    case Kind::kZenny:
        if (Cheats_Value(Cheat::Zenny) == 1) return false;
        SetCheat(Cheat::Zenny, "cheat.zenny", 1, "1");
        return true;
    case Kind::kFaerie: {
        // With DIV-0245's mod on the default is the mod's speed, which the
        // ini writes as 1 (the launcher's slider at 1 leaves it to the mod).
        const std::uint32_t v = Cheats_FaerieModOn() ? 5u : 1u;
        if (Cheats_Value(Cheat::Faerie) == v) return false;
        SetCheat(Cheat::Faerie, "cheat.faerie", v, "1");
        return true;
    }
    case Kind::kSteal: return Cheats_Value(Cheat::Steal) ? StepKind(k, 1) : false;
    case Kind::kLearn: return Cheats_Value(Cheat::Learn) ? StepKind(k, 1) : false;
    case Kind::kEnemyInfo: return Cheats_Value(Cheat::EnemyInfo) ? StepKind(k, 1) : false;
    default: bof3::Fatal("config_pages: Defaults of row kind %u", static_cast<unsigned>(k));
    }
}

// --- bof3x.ini -----------------------------------------------------------------------------

// The file beside the game program, where the launcher reads and writes it
// (on Android the home, as the start reads it there).
std::filesystem::path IniPath() {
#if defined(__ANDROID__) || defined(__APPLE__)   // macOS: bof3x.app is not written to (common/home.h)
    return std::filesystem::path(bof3x::HomeDir()) / "bof3x.ini";
#else
    std::string self;
    if (!bof3::os::ModulePath(reinterpret_cast<const void*>(&IniPath), &self)) return {};
    const std::filesystem::path p = bof3::os::PathOfUtf8(self.c_str());
    if (p.empty()) return {};
    return p.parent_path() / "bof3x.ini";
#endif
}

// `text` with the line `key=...` given `value`: the first line that starts
// with `key=` is replaced and keeps its line ending; with none, a line is
// added at the end, with the file's line ending (CR LF in an empty file, as
// the launcher writes). Every other byte is as it was.
std::string IniEdit(const std::string& text, const std::string& key, const std::string& value) {
    const std::string head = key + "=";
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t end = text.find('\n', at);
        const std::size_t next = end == std::string::npos ? text.size() : end + 1;
        if (end == std::string::npos) end = text.size();
        if (text.compare(at, head.size(), head) == 0) {
            std::size_t stop = end;
            if (stop > at && text[stop - 1] == '\r') --stop;
            return text.substr(0, at) + head + value + text.substr(stop);
        }
        at = next;
    }
    const bool crlf = text.empty() || text.find("\r\n") != std::string::npos;
    std::string out = text;
    if (!out.empty() && out.back() != '\n') out += crlf ? "\r\n" : "\n";
    out += head + value + (crlf ? "\r\n" : "\n");
    return out;
}

bool EnvSet(const char* name) {
    char v[4];
    return bof3::os::GetEnv(name, v, sizeof v) != 0;
}

void SelfTest() {
    const auto check = [](bool ok, const char* what) {
        if (!ok) bof3::Fatal("config_pages self-test: %s", what);
    };
    check(IniEdit("a=1\r\nb=2\r\n", "b", "5") == "a=1\r\nb=5\r\n", "a line replaced");
    check(IniEdit("a=1\nb=2", "b", "5") == "a=1\nb=5", "a last line with no ending replaced");
    check(IniEdit("a=1\r\n", "c", "x") == "a=1\r\nc=x\r\n", "a line added");
    check(IniEdit("a=1\nab=2\n", "b", "3") == "a=1\nab=2\nb=3\n", "a key that ends another key is not that key");
    check(IniEdit("", "k", "v") == "k=v\r\n", "an empty file");
    check(IniEdit("# b=1\r\nb=2\r\n", "b", "3") == "# b=1\r\nb=3\r\n", "a comment is not the line");
    check(StepMultiplier(1, 1, false) == 2 && StepMultiplier(10, 1, false) == 0 && StepMultiplier(0, -1, false) == 10, "the multipliers wrap");
    check(StepMultiplier(0, 1, true) == 2 && StepMultiplier(2, -1, true) == 0, "the mod's 1 is not a choice");
    for (unsigned i = 0; i < kShapes; ++i) check(ShapeIndex(kShapeModes[i]) == static_cast<int>(i), "each picture shape once");
    bof3::Log("config_pages self-test: the ini's line edit and the multipliers' steps");
}

}  // namespace

void Arm() {
    if (bof3::WantsShadow("config_pages")) SelfTest();
    static const std::uint8_t was = 0, is = 1;
    bof3::PatchBytes("ConfigPages", &g_on, &was, &is, 1);
    bof3::Log("DIV-0258    the Config screen's QoL and Cheat pages: %s",
              g_on == 0 ? "off" : Lang_Latin() ? "on" : "not under this language (the pages' words need a Latin layer)");
}

void Opening(Where where) {
    g_where = where;
    g_page = where == Where::kTitleRow ? Page::kQol : Page::kConfig;
}

bool Shown() { return g_on != 0 && Lang_Latin() && g_where != Where::kNewGame; }

Page Now() { return Shown() ? g_page : Page::kConfig; }

unsigned Buttons() {
    if (!Shown()) return 2;
    return g_where == Where::kTitleRow ? 3 : 4;
}

Page ButtonPage(unsigned button) {
    if (!Shown() || button < 2 || button >= Buttons()) bof3::Fatal("config_pages: button %u of %u", button, Buttons());
    // The pages not shown, in the order Config, QoL, Cheat; the title's third
    // row has no Config page.
    unsigned n = 2;
    for (const Page p : {Page::kConfig, Page::kQol, Page::kCheat}) {
        if (p == g_page) continue;
        if (p == Page::kConfig && g_where == Where::kTitleRow) continue;
        if (n == button) return p;
        ++n;
    }
    bof3::Fatal("config_pages: button %u has no page", button);
}

const char* PageName(Page page) {
    switch (page) {
    case Page::kConfig: return "Game";   // five letters fill a button: "Config" ran past its box (the capture of 2026-12-12)
    case Page::kQol: return "QoL";
    case Page::kCheat: return "Cht";   // the owner's word, 2026-12-12: five letters crowd a button
    }
    bof3::Fatal("config_pages: page %u", static_cast<unsigned>(page));
}

const char* ButtonBanner(unsigned button) {
    switch (ButtonPage(button)) {
    case Page::kConfig: return "Open the game's options";
    case Page::kQol: return "Open the QoL options";
    case Page::kCheat: return "Open the Cheat options";
    }
    bof3::Fatal("config_pages: button %u", button);
}

void Show(Page page) {
    if (!Shown()) bof3::Fatal("config_pages: Show with no pages");
    if (page == Page::kConfig && g_where == Where::kTitleRow) bof3::Fatal("config_pages: the title's third row has no Config page");
    g_page = page;
}

unsigned Rows() {
    unsigned n = 0;
    PageRows(Now(), &n);
    return n;
}

Row RowAt(unsigned row) {
    unsigned n = 0;
    const Kind* rows = PageRows(Now(), &n);
    if (row >= n) bof3::Fatal("config_pages: row %u of %u", row, n);
    return Describe(rows[row]);
}

bool Step(unsigned row, int dir) {
    unsigned n = 0;
    const Kind* rows = PageRows(Now(), &n);
    if (row >= n) bof3::Fatal("config_pages: step on row %u of %u", row, n);
    return StepKind(rows[row], dir);
}

bool Defaults() {
    unsigned n = 0;
    const Kind* rows = PageRows(Now(), &n);
    bool any = false;
    for (unsigned i = 0; i < n; ++i) any = DefaultKind(rows[i]) || any;
    return any;
}

void Closing() {
    if (g_changed.empty()) return;
    std::vector<std::pair<std::string, std::string>> changed;
    changed.swap(g_changed);
    // A recorded route must leave the player's file alone, and play the same
    // whatever the file holds.
    if (EnvSet("BOF3X_INPUT") || EnvSet("BOF3X_RECORD")) {
        bof3::Log("DIV-0258    %u setting(s) changed on the options pages; not written to bof3x.ini under an input script",
                  static_cast<unsigned>(changed.size()));
        return;
    }
    const std::filesystem::path path = IniPath();
    std::error_code ec;
    const bool there = !path.empty() && std::filesystem::is_regular_file(path, ec);
#ifdef __ANDROID__
    // A home made on the device has no bof3x.ini until something writes one,
    // and there is no launcher to: made here, as Bof3xSettings.java makes it.
    const bool make = !path.empty() && !std::filesystem::exists(path, ec);
#else
    const bool make = false;
#endif
    if (!there && !make) {
        bof3::Log("DIV-0258    %u setting(s) changed on the options pages; no bof3x.ini beside the game, so nothing is written",
                  static_cast<unsigned>(changed.size()));
        return;
    }
    std::string text;
    if (there) {
        std::ifstream in(path, std::ios::in | std::ios::binary);
        if (!in) {
            bof3::Log("DIV-0258    bof3x.ini cannot be read; the options pages' changes last to the end of this run");
            return;
        }
        text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    std::string out = text;
    std::string list;
    for (const auto& kv : changed) {
        out = IniEdit(out, kv.first, kv.second);
        list += (list.empty() ? "" : ", ") + kv.first + "=" + kv.second;
    }
    if (out != text) {
        // Written beside the file and moved over it, so that a stop in the
        // middle leaves the player's file whole.
        std::filesystem::path temp = path;
        temp += ".new";
        {
            std::ofstream f(temp, std::ios::out | std::ios::binary | std::ios::trunc);
            f.write(out.data(), static_cast<std::streamsize>(out.size()));
            f.flush();
            if (!f) {
                bof3::Log("DIV-0258    bof3x.ini cannot be written; the options pages' changes last to the end of this run");
                std::filesystem::remove(temp, ec);
                return;
            }
        }
        std::filesystem::rename(temp, path, ec);
        if (ec) {
            bof3::Log("DIV-0258    bof3x.ini cannot be replaced (%s); the options pages' changes last to the end of this run",
                      ec.message().c_str());
            std::filesystem::remove(temp, ec);
            return;
        }
    }
    bof3::Log("DIV-0258    bof3x.ini: %s", list.c_str());
}

}  // namespace config_pages
