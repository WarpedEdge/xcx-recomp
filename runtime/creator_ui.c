// The character creator's UI object, for the creator hooks (creator_ui.h; docs/character-creator.md).
//
// The creator keeps one UI object while it is open (New Game and the field's avatar editing use the same class). Its
// update runs every frame and is the creator object's own member (main+0x76a7b4 stores it at UI+0x668), so its x0 is
// the UI. The hooks that read the UI ask creator_ui() first: the grid widget's set-cursor is shared code, and the object
// is freed when the creator closes, so outside the creator they read nothing. The first creator_ui() that finds the
// creator gone drops the object, so nothing keeps the freed address and the next creator is noted (and logged) as new.
#include "creator_ui.h"
#include "avatar_beard.h"
#include "host.h"

static uint64_t ui_obj;
static uint64_t seen_at;   // frame_step_ticks() when ui_obj was last seen

void creator_ui_seen(uint64_t ui) {
    if (!ui) return;
    __atomic_store_n(&seen_at, frame_step_ticks(), __ATOMIC_RELAXED);
    if (__atomic_exchange_n(&ui_obj, ui, __ATOMIC_RELAXED) != ui) rt_log("creator: UI object %#llx", (unsigned long long)ui);
}

void creator_ui_tick(Cpu *c) {
    creator_ui_seen(c->x[0]);
    avatar_beard_tick(c->x[0]);
}

uint64_t creator_ui(void) {
    uint64_t ui = __atomic_load_n(&ui_obj, __ATOMIC_RELAXED);
    if (!ui) return 0;
    if (frame_step_ticks() - __atomic_load_n(&seen_at, __ATOMIC_RELAXED) < CREATOR_UI_LIVE_TICKS) return ui;
    // gone: drop it unless a creator_ui_seen() has just noted another object
    if (__atomic_compare_exchange_n(&ui_obj, &ui, 0, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED))
        rt_log("creator: UI object %#llx gone", (unsigned long long)ui);
    return 0;
}
