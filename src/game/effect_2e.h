// Effect kinds 0x48 (states 7..12) and 0x4A..0x4E (round thirteen, wave two,
// group E2E, the band 0x4789D0..0x47B7CF): the sub-states of kind 0x48's states
// 7..12 (each a dispatcher by +2 through its own table; kind 0x49's table,
// which overlaps kind 0x48's three entries on, reaches the same ones as its
// states 4..9), five kinds each a dispatcher by +1 and its states, and the
// helpers they call - a lit sphere of 0x1E2 points, a trail of 64 points, 32
// debris, a spark line, a rising column. docs/effect_2e.md.
#pragma once

extern "C" {

// Kind 0x49's variant 4 (E2D's dispatcher 0x4789B0 by +2): a ring at 0x92D1C8.
void __cdecl EffectKind49_V4Start(void);
void __cdecl EffectKind49_V4Swell(void);
void __cdecl EffectKind49_V4Widen(void);
void __cdecl EffectKind49_V4Lift(void);
// State 8: a spiral record at 0x92C4A4, turning up.
void __cdecl EffectKind49_V5Run(void);
void __cdecl EffectKind49_V5Start(void);
void __cdecl EffectKind49_V5Turn(void);
// State 9: sparks at the leader.
void __cdecl EffectKind49_V6Run(void);
void __cdecl EffectKind49_V6Start(void);
void __cdecl EffectKind49_V6Emit(void);
void __cdecl EffectKind49_V6Drain(void);
// State 10: the spiral at the leader, turning down.
void __cdecl EffectKind49_V7Run(void);
void __cdecl EffectKind49_V7Start(void);
void __cdecl EffectKind49_V7Turn(void);
// State 11: the sphere at the leader.
void __cdecl EffectKind49_V8Run(void);
void __cdecl EffectKind49_V8Start(void);
void __cdecl EffectKind49_V8Draw(void);
// State 12: a burst record at 0x92C060 that travels, holds, grows and shrinks.
void __cdecl EffectKind49_V9Run(void);
void __cdecl EffectKind49_V9Start(void);
void __cdecl EffectKind49_V9Travel(void);
void __cdecl EffectKind49_V9Hold(void);
void __cdecl EffectKind49_V9Grow(void);
void __cdecl EffectKind49_V9Shrink(void);

// original 0x479970: the mean of two angles of 12 bits, taken the short way
// round (0x800 added when they lie 0x800 or more apart). Answers in eax.
std::int32_t __cdecl EffectAngle_Mean(unsigned a, unsigned b);
// original 0x47A560: the unit sphere's 0x1E2 vertices (15 rings of 32 and the
// two poles, 0x1000 = 1), its 0x200 quads and each vertex's shade under the
// light (0, 0x1000, 0x1000) normalised. al 0.
unsigned char __cdecl EffectSphere_Build(void);
// original 0x47A780: the sphere about Sprite_Current's point (each unit
// vertex << 5 in 16.16: two cells), projected and drawn as 0x200
// semi-transparent Gouraud quads. al 0.
unsigned char __cdecl EffectSphere_Draw(void);

// Kind 0x4A: a trail of 64 points after Sprite_Objects[1]; Effect_KindHandlers[0x4A].
void __cdecl EffectKind4A_Run(void);
void __cdecl EffectKind4A_Start(void);
void __cdecl EffectKind4A_Follow(void);
void __cdecl EffectKind4A_TrailInit(void);
void __cdecl EffectKind4A_TrailStep(void);
void __cdecl EffectKind4A_TrailDraw(void);
// original 0x47AF10: a fan of 32 Gouraud triangles round `point`'s screen
// position, its radius `size` (the low word) scaled to the point's depth; the
// centre shaded `centre`, the rim `rim` (bytes).
void __cdecl EffectKind4A_DrawGlow(const std::int32_t* point, unsigned size, unsigned centre, unsigned rim);

// Kind 0x4B: the lighthouse globe's 32 light rays (each a debris record) at a fixed cell; Effect_KindHandlers[0x4B].
void __cdecl EffectKind4B_Run(void);
void __cdecl EffectKind4B_Start(void);
void __cdecl EffectKind4B_TurnRays(void);
// original 0x47B070: one debris record of 0x2C set at Sprite_Current's point.
void __cdecl EffectKind4B_RayInit(unsigned char* debris);

// Kind 0x4C: a spark line at a fixed cell for 300 frames; Effect_KindHandlers[0x4C].
void __cdecl EffectKind4C_Run(void);
void __cdecl EffectKind4C_Start(void);
void __cdecl EffectKind4C_Crackle(void);
void __cdecl EffectKind4C_DrawSpark(void);

// Kind 0x4D: a column rising at its point; Effect_KindHandlers[0x4D].
void __cdecl EffectKind4D_Run(void);
void __cdecl EffectKind4D_Start(void);
void __cdecl EffectKind4D_Rise(void);
void __cdecl EffectKind4D_Fade(void);
void __cdecl EffectKind4D_DrawColumn(void);

// Kind 0x4E: a disc at the leader's screen point; Effect_KindHandlers[0x4E].
void __cdecl EffectKind4E_Run(void);
void __cdecl EffectKind4E_Start(void);
void __cdecl EffectKind4E_Grow(void);
void __cdecl EffectKind4E_Glow(void);
void __cdecl EffectKind4E_Shrink(void);

}  // extern "C"


namespace effect_2e {
// BOF3X_SHADOW=effect_2e: the start-up fuzz, effect_2e_fuzz.cpp. Clones every
// original before Effect2E_Inject patches it.
void SelfTest();
}  // namespace effect_2e
