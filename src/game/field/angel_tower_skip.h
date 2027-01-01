#pragma once

// DIV-0278 AngelTowerSkip (docs/angel-tower-ledge.md 11): a fight in Angel
// Tower's area 83 leaves the battle placement map as the Western PlayStation
// discs leave it. Called when a battle gives the field back (GameMode5_Leave).
// Nothing with the switch off (BOF3X_OFF=AngelTowerSkip), or in another area.
void AngelTowerSkip_BattleOver();
// DIV-0278's switch, on by default.
void AngelTowerSkip_Inject();
