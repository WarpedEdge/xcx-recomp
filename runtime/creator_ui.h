// The character creator's UI object, for the creator hooks (docs/character-creator.md; the sites are in
// recomp/avatar_hair.py). Built in every build; only builds lifted with gen.py --avatar-hair-hook call it.
#pragma once
#include <stdint.h>
#include "cpu.h"

// Words of the creator's UI object.
#define CREATOR_UI_FACE 0x7c8   // u32: the base face the creator edits (0 to 6 male, 7 to 13 female), set by the record loader
#define CREATOR_UI_GRID 0x3f38  // u64: the Hair tab's grid widget
// The update runs every frame; this many frame_step_ticks() without it (or the record loader) mean the creator is gone.
#define CREATOR_UI_LIVE_TICKS 20

// Entry of the creator UI's per-frame update (main+0x768d50, the UI object in x0).
void creator_ui_tick(Cpu *c);
// Entry of the record loader (main+0x769ee0, the UI object in x0). The creator's constructor runs it before the first update.
void creator_ui_seen(uint64_t ui);
// The creator's UI object while the creator is up (its update or its record loader ran in the last few frames), else 0.
// The first call that finds the creator gone forgets the object: it stays 0 until creator_ui_seen() notes one again.
uint64_t creator_ui(void);
