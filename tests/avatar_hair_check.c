// runtime/avatar_hair.c and runtime/creator_ui.c on a made-up creator UI object (tests/avatar_hair_check.py). Guest
// addresses are host addresses, so the UI object is a host buffer.
#include <stdio.h>
#include <string.h>

#include "avatar_beard.h"
#include "avatar_hair.h"
#include "creator_ui.h"
#include "host.h"

static uint64_t ticks;
uint64_t frame_step_ticks(void) { return ticks; }
static int logs;
void rt_log(const char *fmt, ...) { (void)fmt; logs++; }
// runtime/creator_ui.c hands each update to runtime/avatar_beard.c too (tests/avatar_beard_check.c covers it).
void avatar_beard_tick(uint64_t ui) { (void)ui; }

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static _Alignas(16) uint8_t ui[0x4000];
static _Alignas(16) uint8_t grid[16], other_grid[16];

static void set_face(uint32_t face) { memcpy(ui + CREATOR_UI_FACE, &face, 4); }

// The AvtChrID reader's hook for one row: the answer it leaves in x0, or -1 when the reader runs on.
static int64_t avt(uint32_t row) {
    uint32_t handle = row;
    Cpu c;
    memset(&c, 0, sizeof c);
    c.x[0] = (uint64_t)(uintptr_t)&handle;
    return avatar_hair_avt(&c) ? (int64_t)c.x[0] : -1;
}

static uint32_t setcursor(void *g, uint32_t flag) {
    Cpu c;
    memset(&c, 0, sizeof c);
    c.x[0] = (uint64_t)(uintptr_t)g;
    c.x[1] = 40;
    c.x[2] = flag;
    avatar_hair_setcursor(&c);
    return (uint32_t)c.x[2];
}

int main(void) {
    static const uint32_t male[] = {1, 30, 56, 134, 135, 136};
    static const uint32_t female[] = {57, 100, 113, 133, 137, 141};
    static const uint32_t story[] = {114, 123, 132};
    static const uint32_t outside[] = {0, 142, 0xffff};
    static const uint32_t male_faces[] = {0, 3, 6}, female_faces[] = {7, 10, 13};
    uint64_t g = (uint64_t)(uintptr_t)grid;
    memcpy(ui + CREATOR_UI_GRID, &g, 8);

    // before the creator is seen nothing is answered
    set_face(0);
    CHECK(avt(1) == -1, "no creator yet: row 1 answered");
    CHECK(setcursor(grid, 0) == 0, "no creator yet: the scroll flag changed");

    // the record loader's entry makes the creator live before its first update
    ticks = 1000;
    creator_ui_seen((uint64_t)(uintptr_t)ui);
    CHECK(creator_ui() == (uint64_t)(uintptr_t)ui, "the loader's UI is not the creator's");

    for (size_t f = 0; f < 3; f++) {
        set_face(male_faces[f]);
        for (size_t i = 0; i < sizeof male / sizeof *male; i++)
            CHECK(avt(male[i]) == male_faces[f], "male face %u: male row %u not listed", male_faces[f], male[i]);
        for (size_t i = 0; i < sizeof female / sizeof *female; i++)
            CHECK(avt(female[i]) == -1, "male face %u: female row %u listed", male_faces[f], female[i]);
        set_face(female_faces[f]);
        for (size_t i = 0; i < sizeof female / sizeof *female; i++)
            CHECK(avt(female[i]) == female_faces[f], "female face %u: female row %u not listed", female_faces[f], female[i]);
        for (size_t i = 0; i < sizeof male / sizeof *male; i++)
            CHECK(avt(male[i]) == -1, "female face %u: male row %u listed", female_faces[f], male[i]);
        for (size_t i = 0; i < sizeof story / sizeof *story; i++) {
            set_face(male_faces[f]);
            CHECK(avt(story[i]) == -1, "face %u: story row %u listed", male_faces[f], story[i]);
            set_face(female_faces[f]);
            CHECK(avt(story[i]) == -1, "face %u: story row %u listed", female_faces[f], story[i]);
        }
        for (size_t i = 0; i < sizeof outside / sizeof *outside; i++)
            CHECK(avt(outside[i]) == -1, "row %u outside the table listed", outside[i]);
    }
    static const uint32_t no_face[] = {14, 32, 0xffffffffu};
    for (size_t i = 0; i < sizeof no_face / sizeof *no_face; i++) {
        set_face(no_face[i]);
        CHECK(avt(1) == -1 && avt(57) == -1, "face word %u answered", no_face[i]);
    }

    // the scroll flag: raised for the Hair grid only, and only from 0
    CHECK(setcursor(grid, 0) == 1, "hair grid: flag 0 not raised");
    CHECK(setcursor(grid, 1) == 1, "hair grid: flag 1 changed");
    CHECK(setcursor(other_grid, 0) == 0, "another grid: flag raised");
    CHECK(setcursor(NULL, 0) == 0, "no grid: flag raised");

    // the update keeps the creator live; without it for CREATOR_UI_LIVE_TICKS the hooks leave everything alone
    Cpu c;
    memset(&c, 0, sizeof c);
    c.x[0] = (uint64_t)(uintptr_t)ui;
    ticks += CREATOR_UI_LIVE_TICKS - 1;
    creator_ui_tick(&c);
    ticks += CREATOR_UI_LIVE_TICKS - 1;
    set_face(2);
    CHECK(avt(56) == 2, "just inside the window after the update: row 56 not listed");
    ticks += 1;
    CHECK(creator_ui() == 0, "a full window after the update the creator is still up");
    CHECK(avt(56) == -1, "creator gone: row 56 answered");
    CHECK(setcursor(grid, 0) == 0, "creator gone: the scroll flag changed");
    creator_ui_seen(0);
    CHECK(creator_ui() == 0, "a null UI made the creator live");

    // up, then down, then asked again: the object was dropped, so even a clock back inside the window reads nothing,
    // and a creator opened again at the same address is noted as a new one
    ticks -= 1;
    CHECK(creator_ui() == 0, "the closed creator's UI object was kept");
    CHECK(avt(56) == -1, "closed creator: row 56 answered");
    CHECK(setcursor(grid, 0) == 0, "closed creator: the scroll flag changed");
    int logged = logs;
    creator_ui_seen((uint64_t)(uintptr_t)ui);
    CHECK(creator_ui() == (uint64_t)(uintptr_t)ui, "the reopened creator is not up");
    CHECK(logs == logged + 1, "the reopened creator's UI object was not logged as new");

    printf("%s: %d failures\n", failures ? "FAIL" : "ok", failures);
    return failures != 0;
}
