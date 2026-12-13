// tools/move_funcs.py (docs/source-layout-round.md). The functions of menu.cpp are declared
// by symbols.gen.h (each has an `impl` in symbols.toml).
#pragma once

void Menu_Inject();
void MenuFromFieldO_Inject();

// DIV-0258 (game/config_pages.h; menu.cpp): Menu_DrawButtonRow's buttons of
// `set` and `extras` more to their right, labelled with plain text of ours.
void Menu_DrawButtonRowWith(int x, int y, int set, int sel, const char* const* extra, unsigned extras);
