// DIVERGENCE DIV-0258: two options pages of ours on the Config screen, QoL
// and Cheat, and the settings they change during play (docs/config-pages.md;
// IDEAS I65, the owner's calls of 2026-12-12).
//
// The Config screen (title.cpp's ConfigScreen_*, the game's own) has one
// panel of six rows under two buttons, Quit and Init. With this on it has up
// to three panels, and a button for each panel that is not shown:
//
//   in play (the field menu's Config)   Config, QoL, Cheat   four buttons
//   the title menu's third row          QoL, Cheat           three buttons
//   New Game's options (DIV-0232)       Config               Capcom's two
//
// This file is the pages' model: which page is shown, each row's label,
// choices and state, and the change a left or a right makes. It draws
// nothing and reads no input; title.cpp does both, with the Config screen's
// own boxes, fonts, hand and sounds.
//
// The rows' settings are the launcher's (docs/launcher-settings.md 3): the
// game reads each from the environment at the start, as before. A change
// here takes effect at once and is written to bof3x.ini beside the game
// when the screen closes, so the launcher's pages show it and the next
// start has it.
//
// The switch: the code name ConfigPages (BOF3X_OFF), on by default. The
// pages' words are English and are drawn with a Latin layer's cells, so
// they are on only under a Latin layer (Lang_Latin); under the original
// Chinese and under ja-JP the screen is Capcom's.
#pragma once

#include <cstdint>

namespace config_pages {

enum class Page : std::uint8_t { kConfig, kQol, kCheat };

// Where the Config screen opened.
enum class Where : std::uint8_t { kPlay, kTitleRow, kNewGame };

// InjectAll, after every module's self-test (rest_4f's fuzz compares
// Capcom's Config screen): the PatchBytes of ConfigPages.
// BOF3X_SHADOW=config_pages runs the self-test first.
void Arm();

// The Config screen's opening state, each frame of it: the page the screen
// starts on (Config in play and at New Game, QoL on the title's third row).
void Opening(Where where);

// True when the screen that is open has pages: ConfigPages on, a Latin
// layer, and not New Game's options. False: every caller draws and steps as
// the original does.
bool Shown();

// The page shown; kConfig when Shown() is false.
Page Now();

// The buttons of the top bar: 2 when Shown() is false, else 2 and one for
// each other page.
unsigned Buttons();

// Button 2 or 3: the page it opens. A Fatal on another number.
Page ButtonPage(unsigned button);

// The page's name on its button: "Game" (the game's own page), "QoL", "Cht" (the Cheat page).
const char* PageName(Page page);

// The banner's line while the hand is on button 2 or 3.
const char* ButtonBanner(unsigned button);

// A button was confirmed: the page to show.
void Show(Page page);

// The rows of the page shown: 0 on kConfig (the game's own six).
unsigned Rows();

struct Row {
    const char* label;       // at most 10 characters
    unsigned count;          // the choices, 2..4; 1 on a scroll row
    const char* option[4];
    int x[4];                // each choice's centre, from the options' left edge (the disc's own numbers)
    int chosen;              // the choice in effect
    bool scroll;             // the value in effect alone, an arrow at each side of it
    const char* disabled;    // null, or the words drawn in place of the choices ("Disabled: Ranked")
    const char* banner;      // the banner's line with the hand on this row
};

// Row `row` of the page shown, as it stands now. A Fatal past Rows().
Row RowAt(unsigned row);

// Left (-1) or right (+1) on row `row`: the next choice that can be taken.
// True when the setting changed. A disabled row answers false.
bool Step(unsigned row, int dir);

// Init on the page shown: each row that is not disabled back to the
// launcher's default. True when a setting changed.
bool Defaults();

// The screen closes: the settings changed since it opened are written to
// bof3x.ini. Nothing under an input script (BOF3X_INPUT, BOF3X_RECORD), and
// nothing when the file is not there (a start without the launcher).
void Closing();

}  // namespace config_pages
