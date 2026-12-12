// Every hairstyle cut for the avatar's gender in the character creator's Hair list, on every face (avatar_hair.h;
// docs/character-creator.md).
//
// The creator lists the rows of ITM_AvatarHairList whose AvtChrID equals the base face it edits (the UI's face word).
// Every reader that builds or searches that list compares the AvtChrID with that word, so answering it for a row puts the
// row on the face's list everywhere at once: the grid's items, the cursor's start position, the pick and the stored
// choice. The game keeps the choice as the hairstyle's ResourceID, so it stays when the creator closes.
#include "avatar_hair.h"
#include "creator_ui.h"
#include "host.h"

#define MALE_FACES 7   // base faces 0 to 6 are male, 7 to 13 female (MNU_AvatarCharList)
#define FACES 14

// The creator's rows by the gender they are cut for (docs/character-creator.md, "Hairstyles per face"). Rows 114 to 132
// are the story characters' (AvtChrID 14 to 32) and are on no list.
typedef struct { uint16_t first, last; } RowRun;
static const RowRun male_rows[] = {{1, 56}, {134, 136}};
static const RowRun female_rows[] = {{57, 113}, {133, 133}, {137, 141}};

static int in_runs(const RowRun *runs, size_t n, uint32_t row) {
    for (size_t i = 0; i < n; i++)
        if (row >= runs[i].first && row <= runs[i].last) return 1;
    return 0;
}

int avatar_hair_listed(uint32_t face, uint32_t row) {
    if (face >= FACES) return 0;
    return face < MALE_FACES ? in_runs(male_rows, sizeof male_rows / sizeof *male_rows, row)
                             : in_runs(female_rows, sizeof female_rows / sizeof *female_rows, row);
}

int avatar_hair_avt(Cpu *c) {
    uint64_t ui = creator_ui();
    if (!ui) return 0;
    uint32_t face = LD32(ui + CREATOR_UI_FACE);
    if (!avatar_hair_listed(face, LD32(c->x[0]))) return 0;
    static uint32_t logged = ~0u;
    if (logged != face) {
        logged = face;
        rt_log("avatar hair: face %u lists every %s hairstyle", face, face < MALE_FACES ? "male" : "female");
    }
    c->x[0] = face;
    return 1;
}

void avatar_hair_setcursor(Cpu *c) {
    uint64_t ui = creator_ui();
    if (ui && c->x[0] && c->x[0] == LD64(ui + CREATOR_UI_GRID) && (uint32_t)c->x[2] == 0) c->x[2] = 1;
}
