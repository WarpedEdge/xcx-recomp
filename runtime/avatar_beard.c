// Mustache and Beard styles in the character creator (avatar_beard.h; docs/character-creator-beards.md).
//
// A head's facial hair is a set of named components: higeUA to higeUD for the Mustache, higeDA to higeDD for the Beard.
// The model controller's facial-hair loop (main+0x32c8a4) sets their floats to 1 or 0 from two bits of the avatar
// record, and the creator's Mustache and Beard grids have two items each (none, the face's own). The head mod that
// tools/beard_mod.py builds gives each of the seven male heads one more component per style (higeU<n>, higeD<n>) and a
// manifest with the style counts. While that mod is installed, this file
//   - makes each grid one item per style long (the extra items show the game's own icon of the second item),
//   - keeps the picked item and the item under the cursor (the game keeps only on or off),
//   - switches on exactly the components of those items on the creator's avatar,
//   - keeps the picks in <profile>/facial-hair.txt, keyed by a hash of the avatar record, so a saved avatar loaded in
//     the creator gets its styles back.
//   - in the field, gives the player's own avatar the styles of its record's line in that file (player_model.c says
//     which model is the player's).
// Every other model keeps the game's own components and has the numbered ones off: they start at 1 and the game never
// sets them. Without the mod there are no numbered components and every hook leaves the game's values alone.
#include "avatar_beard.h"
#include "creator_ui.h"
#include "flag_store.h"
#include "host.h"
#include "player_model.h"
#include "romfs_mods.h"
#include "test_hooks.h"
#include "platform/platform.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAIN_BASE 0x7000000000ull
#define HIGE_CALLER (MAIN_BASE + 0x76d814)   // return address of the creator's category list's HigeType question
#define UI_TAB 0x5fc          // u16: the creator's tab (below 3: the gender and base selection; 5: Hair)
#define UI_CATEGORY 0x708     // u32: the category list's cursor
#define UI_MUSTACHE 0x714     // u32: the Mustache grid's picked item; the record loader sets it to 0 or 1 (record bit 5)
#define UI_BEARD 0x718        // u32: the Beard grid's picked item (record bit 6)
#define UI_FOCUS 0x758        // u32: 1 while the grid has the focus
#define UI_CATS 0x2918        // u64: the category list widget (36-byte items from +0x498 to +0x4a0, the kind at +0xa)
#define UI_RECORD 0xac        // the avatar record the creator edits
#define UI_CHAR 0x69b30       // u64: the creator's character holder; its model controller is [[holder+0x28]+0x7e8]
#define GRID_CURSOR 0xc       // u32 of the grid widget (creator_ui.h CREATOR_UI_GRID)
#define GRID_ITEMS 0x850      // u64 begin and end of the grid's 12-byte items
#define CTL_DIRTY 0x2c0       // u32 of the model controller: bit 2 runs its facial-hair loop again
#define RECORD_BYTES 0x94
#define RECORD_FLAGS 0x57     // bit 5 Mustache on, bit 6 Beard on
#define KIND_MUSTACHE 8       // the category list's kinds
#define KIND_BEARD 9
#define GRID_BEARD 8          // the grid item loop's kind of the Beard grid (7 is the Mustache's; recomp/avatar_beard.py)
#define MALE_FACES 7          // base faces 0 to 6 (MNU_AvatarCharList)
#define COMP_ARRAY 0x10       // the component finder: its entries' array, and at [finder]+0x74 their count
#define COMP_COUNT 0x74
#define COMP_STRIDE 0xb0
#define COMP_VALUE 0xa4       // the float of an entry
#define COMP_MAX 256
#define EDIT_BYTES 6          // a loaded record that differs from the last in at most this many bytes is the player's edit
                              // (a slider step changes one or two); more is another avatar or a preset

// XCX_BEARD_TRACE (runtime/cfg_rows/test_avatar_beard.inc): log what the hooks see.
static int verbose(void) {
    static int v = -1;
    if (!TEST_HOOKS_ON()) return 0;
    if (v < 0) v = test_key_set("XCX_BEARD_TRACE");
    return v;
}

// ---- the manifest: the style counts of the installed head mod

static const uint32_t max_style[2] = {AVATAR_BEARD_MAX_MUSTACHES, AVATAR_BEARD_MAX_BEARDS};
static uint32_t n_style[2];     // [0] Mustache, [1] Beard: the installed mod's counts, 0 without the mod
static uint32_t probed = ~0u;   // romfs_mods_generation() when the manifest was last looked for

#define MANIFEST_NAME "facial-hair-styles.txt"
#define MANIFEST_MAGIC "xcx-facial-hair-styles"
#define MANIFEST_VERSION 1
#define MANIFEST_HEAD "chr/fc/fc111002.wimdo"   // a head file of the mod; the manifest sits beside its romfs folder
#define MANIFEST_TAIL "/romfs/" MANIFEST_HEAD

// The version line and the counts. Every other line (a mesh line of any length, a comment) is skipped. 0, with the
// reason in *why, when the file can't be used.
static int manifest_read(const char *path, uint32_t out[2], const char **why) {
    FILE *f = fopen(path, "r");
    if (!f) {
        *why = "cannot be opened";
        return 0;
    }
    char line[80];
    long got[2] = {0, 0};
    int ok = 1;
    while (ok && fgets(line, sizeof line, f)) {
        size_t n = strlen(line);
        if (n && line[n - 1] != '\n' && !feof(f)) {   // longer than any line read here
            int ch;
            while ((ch = fgetc(f)) != EOF && ch != '\n') {}
            continue;
        }
        char key[32], num[12], extra;
        if (sscanf(line, "%31s %11[-0-9] %c", key, num, &extra) != 2) continue;
        long v = strtol(num, NULL, 10);
        if (!strcmp(key, MANIFEST_MAGIC) && v != MANIFEST_VERSION) {
            *why = "has a format version this build does not know";
            ok = 0;
        } else if (!strcmp(key, "upper")) {
            got[0] = v;
        } else if (!strcmp(key, "lower")) {
            got[1] = v;
        }
    }
    fclose(f);
    if (!ok) return 0;
    for (int i = 0; i < 2; i++) {
        long v = got[i] < 0 ? 0 : got[i] > (long)max_style[i] ? (long)max_style[i] : got[i];
        if (v != got[i]) rt_log("avatar beard: %s: %s %ld is limited to %ld", path, i ? "lower" : "upper", got[i], v);
        out[i] = (uint32_t)v;
    }
    return 1;
}

static int tail_is(const char *s, const char *tail) {   // the file systems' case of the mod's names may differ
    size_t n = strlen(s), t = strlen(tail);
    if (n < t) return 0;
    for (size_t i = 0; i < t; i++) {
        char a = s[n - t + i], b = tail[i];
        if (a != b && !(a >= 'A' && a <= 'Z' && a - 'A' + 'a' == b)) return 0;
    }
    return 1;
}

static void manifest_probe(void) {
    uint32_t was[2] = {n_style[0], n_style[1]};
    n_style[0] = n_style[1] = 0;
    char path[ROMFS_MOD_PATH_CAP];
    const char *why = NULL;
    if (romfs_mod_file(MANIFEST_HEAD, path, sizeof path)) {
        if (tail_is(path, MANIFEST_TAIL)) {
            strcpy(path + strlen(path) - (sizeof MANIFEST_TAIL - 1), "/" MANIFEST_NAME);   // shorter than what it replaces
            manifest_read(path, n_style, &why);
        } else {
            why = "is not beside a romfs folder";
        }
    }
    if (n_style[0] == was[0] && n_style[1] == was[1] && !why) return;
    if (why) rt_log("avatar beard: the head mod's %s %s: the Mustache and Beard grids are the game's", MANIFEST_NAME, why);
    else if (n_style[0] + n_style[1]) rt_log("avatar beard: %u Mustache and %u Beard styles (%s)", n_style[0], n_style[1], path);
    else rt_log("avatar beard: no facial hair styles installed: the Mustache and Beard grids are the game's");
}

// Whether a head mod with styles is installed. The manifest is read again when the enabled mods change.
static int feature_on(void) {
    uint32_t gen = romfs_mods_generation();
    if (gen != probed) {
        probed = gen;
        manifest_probe();
    }
    return n_style[0] + n_style[1] > 0;
}

// ---- the picks file: <profile>/facial-hair.txt
//
// The first line is SIDE_HEAD, then one line "<record key, 16 hex digits> <Mustache style> <Beard style>" per avatar,
// the line used the longest time ago first. A file this build can't read whole (another first line, more lines than
// SIDE_MAX) is left as it is: nothing is written to it for the rest of the run.
#define SIDE_NAME "facial-hair.txt"
#define SIDE_HEAD "xcx-facial-hair-sidecar 1"
#define SIDE_MAX 512
typedef struct { uint64_t key; uint8_t st[2]; } SideLine;
static SideLine side[SIDE_MAX];
static int side_n;
static enum { SIDE_UNREAD, SIDE_READ, SIDE_REFUSED } side_state;
static PlatMutex side_lock = PLAT_MUTEX_INIT;   // held by the creator's hooks and the field's read: they run on two threads
static uint64_t own_key;   // the line this creator visit added or renamed last: an edit of that record renames it

static int side_path(char *out, size_t cap) {
    const char *dir = rt_config()->profile;
    return dir && snprintf(out, cap, "%s/" SIDE_NAME, dir) < (int)cap;
}

static void side_refuse(const char *path, const char *why) {
    side_state = SIDE_REFUSED;
    side_n = 0;
    rt_log("avatar beard: %s %s: it is left as it is, and the picks of this run are not kept", path, why);
}

static void side_load(void) {
    if (side_state != SIDE_UNREAD) return;
    side_state = SIDE_READ;
    char path[ROMFS_MOD_PATH_CAP];
    if (!side_path(path, sizeof path)) return;
    FILE *f = fopen(path, "r");
    if (!f) {
        if (errno != ENOENT) side_refuse(path, "cannot be read");
        return;
    }
    char line[64];
    if (!fgets(line, sizeof line, f) || strcspn(line, "\r\n") != sizeof SIDE_HEAD - 1 || strncmp(line, SIDE_HEAD, sizeof SIDE_HEAD - 1)) {
        fclose(f);
        side_refuse(path, "does not start with \"" SIDE_HEAD "\"");
        return;
    }
    int skipped = 0;
    while (fgets(line, sizeof line, f)) {
        size_t n = strlen(line);
        if (n && line[n - 1] != '\n' && !feof(f)) {   // longer than a line of ours
            int ch;
            while ((ch = fgetc(f)) != EOF && ch != '\n') {}
            skipped++;
            continue;
        }
        unsigned long long k;
        unsigned a, b;
        char extra;
        if (sscanf(line, "%16llx %u %u %c", &k, &a, &b, &extra) != 3 || a > max_style[0] || b > max_style[1]) {
            skipped += strspn(line, " \t\r\n") != n;   // blank lines are not counted
            continue;
        }
        if (side_n == SIDE_MAX) {
            fclose(f);
            side_refuse(path, "has more lines than this build keeps");
            return;
        }
        side[side_n++] = (SideLine){k, {(uint8_t)a, (uint8_t)b}};
    }
    fclose(f);
    rt_log("avatar beard: %d lines read from %s%s", side_n, path, skipped ? " (some lines were not ours and are dropped at the next write)" : "");
}

static void side_save(void) {
    char path[ROMFS_MOD_PATH_CAP];
    if (side_state != SIDE_READ || !side_path(path, sizeof path)) return;
    static char buf[sizeof SIDE_HEAD + SIDE_MAX * 24];   // a line is at most 16 + 1 + 1 + 1 + 1 + 1 characters
    int n = snprintf(buf, sizeof buf, SIDE_HEAD "\n");
    for (int i = 0; i < side_n; i++)
        n += snprintf(buf + n, sizeof buf - (size_t)n, "%016llx %u %u\n", (unsigned long long)side[i].key, side[i].st[0], side[i].st[1]);
    if (!plat_file_write_atomic(path, buf, (size_t)n)) rt_log("avatar beard: cannot write %s", path);
}

static int side_find(uint64_t key) {
    side_load();
    for (int i = 0; i < side_n; i++)
        if (side[i].key == key) return i;
    return -1;
}

// Line i is the one used last now: it moves to the end. Its new index.
static int side_touch(int i) {
    SideLine l = side[i];
    memmove(side + i, side + i + 1, sizeof side[0] * (size_t)(side_n - 1 - i));
    side[side_n - 1] = l;
    return side_n - 1;
}

// The picks of the record key. prev is the record loaded before it: when key is an edit of prev (a slider step, a
// colour) and prev's line is one this visit added, that line is renamed to key, so editing an avatar keeps one line.
// A line the file had before this visit (a saved avatar's) is never renamed.
static void side_put(uint64_t key, unsigned up, unsigned low, uint64_t prev) {
    int i = side_find(key);
    if (side_state != SIDE_READ) return;
    int changed = 0;
    if (i < 0 && prev && prev == own_key && (i = side_find(prev)) >= 0) {
        side[i].key = key;
        own_key = key;
        changed = 1;
    }
    if (i < 0) {
        if (!up && !low) return;   // nothing to keep
        if (side_n == SIDE_MAX) {
            rt_log("avatar beard: %s has %d lines: the one of record %016llx, used the longest time ago, is dropped", SIDE_NAME, SIDE_MAX, (unsigned long long)side[0].key);
            memmove(side, side + 1, sizeof side[0] * (SIDE_MAX - 1));
            side_n--;
        }
        i = side_n++;
        side[i] = (SideLine){key, {0, 0}};
        own_key = key;
        changed = 1;
    }
    changed |= side[i].st[0] != up || side[i].st[1] != low;
    side[i].st[0] = (uint8_t)up;
    side[i].st[1] = (uint8_t)low;
    side_touch(i);
    if (!changed) return;
    side_save();
    if (verbose()) rt_log("avatar beard: %s %016llx -> Mustache %u, Beard %u (%d lines)", SIDE_NAME, (unsigned long long)key, up, low, side_n);
}

static uint64_t record_key(uint64_t rec) {   // FNV-1a of the record without its two on/off bits
    uint64_t h = 1469598103934665603ull;
    for (int i = 0; i < RECORD_BYTES; i++) {
        uint8_t b = (uint8_t)LD8(rec + i);
        if (i == RECORD_FLAGS) b &= (uint8_t)~0x60;
        h = (h ^ b) * 1099511628211ull;
    }
    return h;
}

// ---- the creator's state (the creator's own thread: its update, its loader and its pick handler)

static uint32_t st[2];                   // the picked items: [0] Mustache, [1] Beard (0 none; item n is style n)
static int hov[2] = {-1, -1};            // the item under a grid's cursor while that grid has the focus, else -1
static uint32_t shown[2] = {~0u, ~0u};   // the items the creator's avatar was last told to draw
static uint8_t last_rec[RECORD_BYTES];   // the record the picks belong to
static int have_rec;
static int preset_pending = 1;           // the base selection was up and no avatar was loaded since: the next record
                                         // that differs from the base's is the preset the player chose
static uint64_t last_key;                // the key of the record loaded last
static uint64_t styled_ctl;              // the model controller of the creator's avatar, noted by the update
static __thread uint64_t cur_ctl;        // the controller whose facial-hair loop runs on this thread

static uint32_t face_of(uint64_t ui) { return LD32(ui + CREATOR_UI_FACE); }
static uint32_t eff(int i) { return hov[i] >= 0 ? (uint32_t)hov[i] : st[i]; }   // what the avatar draws: the cursor's, else the pick
static uint64_t creator_ctl(uint64_t ui) {
    uint64_t holder = LD64(ui + UI_CHAR);
    uint64_t w = holder ? LD64(holder + 0x28) : 0;
    return w ? LD64(w + 0x7e8) : 0;
}

// The style a face's head draws as its own (the donor lists of tools/beard_mod.py: the mustaches of faces 3 to 6 are
// styles 1 to 4, the beards of faces 1 to 6 are styles 1 to 6). A face with none of its own (face 0) gets style 1.
static uint32_t native_style(uint32_t face, int beard) {
    static const uint8_t mustache[MALE_FACES] = {0, 0, 0, 1, 2, 3, 4}, beards[MALE_FACES] = {0, 1, 2, 3, 4, 5, 6};
    uint32_t n = face < MALE_FACES ? (beard ? beards[face] : mustache[face]) : 0;
    return n ? n : 1;
}

uint32_t avatar_beard_count(uint64_t ui, int kind, uint32_t real) {
    if (real != 2 || !feature_on() || face_of(ui) >= MALE_FACES) return real;
    return 1 + n_style[kind == GRID_BEARD];
}

uint32_t avatar_beard_item(uint64_t ui, uint32_t index, uint32_t cur, uint64_t vec) {
    if (index < 2 || !feature_on() || face_of(ui) >= MALE_FACES) return cur;
    uint64_t b = LD64(vec), e = LD64(vec + 8);
    return e >= b + 8 ? LD32(b + 4) : cur;   // the game's second id: every style item looks like the face's own
}

static void pick(uint64_t ui, int upper, uint32_t index) {
    if (!feature_on() || face_of(ui) >= MALE_FACES) return;
    int i = upper ? 0 : 1;
    st[i] = index <= n_style[i] ? index : 0;
    rt_log("avatar beard: %s item %u picked", upper ? "Mustache" : "Beard", st[i]);
    uint64_t key = record_key(ui + UI_RECORD);
    side_put(key, st[0], st[1], last_key);
    last_key = key;
}

static void loaded(uint64_t ui, uint64_t rec) {
    uint32_t face = face_of(ui);
    if (!feature_on() || face >= MALE_FACES) return;
    uint8_t flags = (uint8_t)LD8(rec + RECORD_FLAGS);
    uint8_t cur[RECORD_BYTES];
    for (int i = 0; i < RECORD_BYTES; i++) cur[i] = (uint8_t)LD8(rec + i);
    int diff = 0;
    if (have_rec)
        for (int i = 0; i < RECORD_BYTES; i++) diff += cur[i] != last_rec[i] && i != RECORD_FLAGS;
    uint64_t key = record_key(rec);
    uint32_t tab = LD16(ui + UI_TAB);
    // A record that differs in a few bytes is the player editing. One loaded at the base selection, or the first after
    // it, is the preset the player chose: it starts with what the record says, never with what an earlier visit left in
    // the file. Any other record that differs in more bytes is a saved avatar the file may know, or the same avatar with
    // another hairstyle or hair colour, which keeps the picks. While the cursor is on a grid item the game loads preview
    // records of its own; those are never another avatar.
    int preset = tab < 3 || !have_rec || preset_pending;
    int hovering = hov[0] >= 0 || hov[1] >= 0;
    int fresh = !have_rec || (diff > EDIT_BYTES && !hovering);
    int k = fresh && !preset ? side_find(key) : -1;
    uint8_t known[2] = {0, 0};
    if (k >= 0) {
        memcpy(known, side[side_touch(k)].st, sizeof known);
        if (k != side_n - 1) side_save();   // the file keeps the order lines are dropped in
        own_key = 0;
    }
    if (fresh && diff > EDIT_BYTES && tab >= 3) preset_pending = 0;
    int keep = fresh && !preset && k < 0 && have_rec;
    uint64_t prev = last_key;
    if (fresh) {
        for (int i = 0; i < 2; i++) st[i] = k >= 0 ? known[i] : keep ? st[i] : 0;
        if (keep) side_put(key, st[0], st[1], 0);
        if (verbose() || k >= 0)
            rt_log("avatar beard: record %016llx loaded (%d bytes differ): %s, Mustache %u, Beard %u", (unsigned long long)key, diff,
                   k >= 0 ? "its picks were kept" : keep ? "the same avatar" : "a preset", st[0], st[1]);
    }
    memcpy(last_rec, cur, sizeof cur);
    have_rec = 1;
    last_key = key;
    for (int i = 0; i < 2; i++) {
        int on = flags >> (5 + i) & 1;
        if (!on && !hovering) st[i] = 0;
        else if (on && !st[i] && !hovering && fresh) st[i] = known[i] ? known[i] : native_style(face, i);   // "on" with no style yet
        if (st[i] > n_style[i]) st[i] = n_style[i];
        if (!hovering) ST32(ui + (i ? UI_BEARD : UI_MUSTACHE), st[i]);
    }
    if (!hovering && !fresh) side_put(key, st[0], st[1], prev);
    if (verbose())
        rt_log("avatar beard: record %016llx flags %#x, fresh %d, hovering %d -> Mustache %u, Beard %u", (unsigned long long)key, flags, fresh, hovering, st[0], st[1]);
}

void avatar_beard_pick(uint64_t ui, int upper, uint32_t index) {
    plat_mutex_lock(&side_lock);
    pick(ui, upper, index);
    plat_mutex_unlock(&side_lock);
}

void avatar_beard_loaded(uint64_t ui, uint64_t rec) {
    plat_mutex_lock(&side_lock);
    loaded(ui, rec);
    plat_mutex_unlock(&side_lock);
}

// XCX_BEARD_TRACE: what the hooks were asked and what they cost (one thread at a time asks: the counts are a guide)
static struct { unsigned components, creator, field, loops, keys; uint64_t ns; unsigned since; } calls;

// ---- the field: the player's own avatar
//
// The game data object keeps the player's avatar record GD_PLAYER_RECORD bytes in, in the layout the creator edits, so
// its key finds the line the creator wrote for it. While that line has a style, a male avatar's head is styled with it
// when player_model.c says its model is the player's own. Without one no model is asked about and every numbered
// component stays off, as on any other model.
#define GD_PLAYER_RECORD 0xf8
#define FIELD_READ_GAP 30     // ticks between two reads of the player's record: each facial-hair loop sets eight components
#define CTL_FLAGS 0x2bc       // u32 of the model controller: & AVATAR_MASK is AVATAR_MALE on a male avatar
#define AVATAR_MASK 0x1c
#define AVATAR_MALE 0xc

static uint64_t field_at;     // frame_step_ticks() + 1 of the last read, 0 before any
static uint32_t field_word;   // what it found: Mustache | Beard << 8, 0 when the record has no line or no style

static uint32_t field_picks(void) {
    uint64_t now = frame_step_ticks(), at = __atomic_load_n(&field_at, __ATOMIC_RELAXED);
    if (at && now + 1 - at < FIELD_READ_GAP) return __atomic_load_n(&field_word, __ATOMIC_RELAXED);
    __atomic_store_n(&field_at, now + 1, __ATOMIC_RELAXED);
    uint64_t gd = LD64(MAIN_BASE + GAME_DATA), key = gd ? record_key(gd + GD_PLAYER_RECORD) : 0;
    uint32_t w = 0;
    if (verbose()) calls.keys += gd != 0;
    if (gd) {
        plat_mutex_lock(&side_lock);
        int i = side_find(key);
        if (i >= 0) w = side[i].st[0] | (uint32_t)side[i].st[1] << 8;
        plat_mutex_unlock(&side_lock);
    }
    static uint64_t logged_key = 1;
    if (verbose() && key != logged_key) {
        logged_key = key;
        rt_log("avatar beard: the player's record is %016llx: Mustache %u, Beard %u", (unsigned long long)key, w & 0xff, w >> 8);
    }
    __atomic_store_n(&field_word, w, __ATOMIC_RELAXED);
    return w;
}

static __thread uint64_t asked_ctl;   // the controller this thread's facial-hair loop asked about, and the answer
static __thread int asked;

// The styles the model of the running facial-hair loop draws as the player's own: 1 with them in want.
static int field_styled(uint32_t want[2]) {
    uint32_t w = field_picks();
    if (!w || (LD32(cur_ctl + CTL_FLAGS) & AVATAR_MASK) != AVATAR_MALE) return 0;
    if (asked_ctl != cur_ctl) {
        asked_ctl = cur_ctl;
        asked = player_model_is_players(cur_ctl);
        if (verbose()) rt_log("avatar beard: controller %#llx is the player's: %d (tick %llu)", (unsigned long long)cur_ctl, asked, (unsigned long long)frame_step_ticks());
    }
    if (asked != PLAYER_MODEL_YES) return 0;
    want[0] = w & 0xff;
    want[1] = w >> 8 & 0xff;
    return 1;
}

// ---- the head's components

static int hige_at(uint64_t name) {   // the name starts with "hige"
    return LD8(name) == 'h' && LD8(name + 1) == 'i' && LD8(name + 2) == 'g' && LD8(name + 3) == 'e';
}
static uint32_t style_at(uint64_t name, int *beard) {   // higeU<n> or higeD<n> (one digit, 1 to 9): n, else 0
    uint8_t k = (uint8_t)LD8(name + 4), d = (uint8_t)LD8(name + 5);
    if ((k != 'U' && k != 'D') || d < '1' || d > '9' || LD8(name + 6)) return 0;
    *beard = k == 'D';
    return d - '0';
}

static void trace_calls(void) {
    unsigned now = (unsigned)frame_step_ticks();
    if (now - calls.since < 600) return;
    rt_log("avatar beard: in the last %u ticks: %u facial-hair loops, %u component sets (%u on the creator's avatar, %u on the player's, %llu us), %u record keys",
           now - calls.since, calls.loops, calls.components, calls.creator, calls.field, (unsigned long long)(calls.ns / 1000), calls.keys);
    PlayerModelCounts m = player_model_counts();
    rt_log("avatar beard: player model: %u questions, %u looks, %u not known again without a look (%u us, %u pages, %u request reads, holders up to %u KiB from their controller, %u controllers with two holders); %u holders kept, %u of them the player's",
           m.questions, m.looks, m.unknowns, m.look_us, m.pages, m.reads, m.far_kib, m.clashes, m.holders, m.players);
    calls.components = calls.creator = calls.field = calls.loops = calls.keys = 0;
    calls.ns = 0;
    calls.since = now;
}

void avatar_beard_ctl(Cpu *c) {
    cur_ctl = c->x[0];
    asked_ctl = 0;
    if (verbose()) calls.loops++;
}

// Every time the game sets one of the head's facial-hair components, the head's whole list is set: on the creator's
// avatar each numbered component is 1 only for the item picked or under the cursor, on the player's own avatar in the
// field only for its picks, and the game's own are 0; on any other model the numbered ones are 0 and the game's own are
// left to it.
static void component(Cpu *c);
void avatar_beard_component(Cpu *c) {
    if (!verbose()) {
        component(c);
        return;
    }
    uint64_t t0 = plat_now_ns();
    component(c);
    calls.ns += plat_now_ns() - t0;
}

static void component(Cpu *c) {
    uint64_t finder = c->x[0], def = LD64(finder), arr = LD64(finder + COMP_ARRAY);
    uint32_t index = (uint32_t)c->x[1], count = def ? LD32(def + COMP_COUNT) : 0;
    if (index >= count || index >= COMP_MAX || !arr) return;
    uint64_t name = LD64(arr + (uint64_t)index * COMP_STRIDE);
    if (!name || !hige_at(name)) return;
    int creator = cur_ctl && cur_ctl == styled_ctl && creator_ui() && feature_on();
    uint32_t want[2] = {eff(0), eff(1)};
    int field = !creator && cur_ctl && feature_on() && field_styled(want);
    int styled = creator || field;
    if (verbose()) {
        calls.components++;
        calls.creator += (unsigned)creator;
        calls.field += (unsigned)field;
        trace_calls();
    }
    for (uint32_t i = 0; i < count && i < COMP_MAX; i++) {
        uint64_t e = arr + (uint64_t)i * COMP_STRIDE, nm = LD64(e);
        if (!nm || !hige_at(nm)) continue;
        int beard = 0;
        uint32_t n = style_at(nm, &beard);
        if (!styled && !n) continue;
        float v = styled && n && n == want[beard] ? 1.0f : 0.0f;
        uint32_t bits;
        memcpy(&bits, &v, sizeof bits);
        ST32(e + COMP_VALUE, bits);
        if (i == index) memcpy(&c->v[0], &v, sizeof v);   // the value the setter is about to store
    }
}

int avatar_beard_hige(Cpu *c) {
    if (c->x[30] != HIGE_CALLER || !feature_on()) return 0;
    uint32_t face = LD32(c->x[0]);
    if (face >= MALE_FACES) return 0;
    if (verbose()) rt_log("avatar beard: face %u has both facial hair rows", face);
    c->x[0] = 2;
    return 1;
}

// ---- the creator UI's update

static uint32_t cat_kind(uint64_t ui) {   // the kind of the category under the category list's cursor, 0 if unknown
    uint64_t w = LD64(ui + UI_CATS);
    if (!w) return 0;
    uint64_t b = LD64(w + 0x498), e = LD64(w + 0x4a0);
    uint32_t idx = LD32(ui + UI_CATEGORY);
    if (e <= b || (e - b) % 36 || (uint64_t)(idx + 1) * 36 > e - b) return 0;
    return LD16(b + (uint64_t)idx * 36 + 0xa);
}

static int grid_items(uint64_t g) {
    uint64_t b = LD64(g + GRID_ITEMS), e = LD64(g + GRID_ITEMS + 8);
    return e > b && (e - b) % 12 == 0 ? (int)((e - b) / 12) : 0;
}

void avatar_beard_tick(uint64_t ui) {
    if (!ui || !feature_on()) return;
    uint32_t tab = LD16(ui + UI_TAB);
    if (tab < 3) {   // back at the gender or base selection: the picks belonged to the avatar that was left
        if (st[0] || st[1] || have_rec) rt_log("avatar beard: back at the base selection: the picks are cleared");
        st[0] = st[1] = 0;
        hov[0] = hov[1] = -1;
        have_rec = 0;
        preset_pending = 1;
        last_key = own_key = 0;
        return;
    }
    if (face_of(ui) >= MALE_FACES) {
        hov[0] = hov[1] = -1;
        return;
    }
    styled_ctl = creator_ctl(ui);
    // The game builds the grids' check mark and cursor from these words, and its record loader sets them to 0 or 1 on
    // every apply (and a preview leaves them so): they always carry the picked item.
    if (LD32(ui + UI_MUSTACHE) != st[0]) ST32(ui + UI_MUSTACHE, st[0]);
    if (LD32(ui + UI_BEARD) != st[1]) ST32(ui + UI_BEARD, st[1]);
    int h[2] = {-1, -1};
    static int grid_focused, cursor_fixes;   // a facial-hair grid had the focus on the last update; updates left to move its cursor
    int on_grid = 0;
    uint64_t g = LD64(ui + CREATOR_UI_GRID);
    uint32_t kind = tab == 5 && LD32(ui + UI_FOCUS) == 1 && g ? cat_kind(ui) : 0;
    if (kind == KIND_MUSTACHE || kind == KIND_BEARD) {
        int beard = kind == KIND_BEARD, cur = (int)LD32(g + GRID_CURSOR), n = grid_items(g);
        on_grid = 1;
        if (!grid_focused) cursor_fixes = 4;
        if (cursor_fixes > 0) {   // the game opens the grid on item 1 when anything is worn: the cursor goes to the worn item
            cursor_fixes--;
            if (st[beard] > 0 && (int)st[beard] < n && cur != (int)st[beard]) {
                ST32(g + GRID_CURSOR, st[beard]);
                cur = (int)st[beard];
            }
        }
        if (cur >= 0 && cur < n) h[beard] = cur;
    }
    grid_focused = on_grid;
    hov[0] = h[0];
    hov[1] = h[1];
    // A hairstyle or hair colour change builds the avatar again with a new controller, whose first facial-hair loop ran
    // before this update knew it: the new controller counts as a change, so the loop runs again.
    static uint64_t last_ctl;
    if (styled_ctl != last_ctl) {
        last_ctl = styled_ctl;
        shown[0] = shown[1] = ~0u;
    }
    if (eff(0) != shown[0] || eff(1) != shown[1]) {
        shown[0] = eff(0);
        shown[1] = eff(1);
        if (styled_ctl) ST32(styled_ctl + CTL_DIRTY, LD32(styled_ctl + CTL_DIRTY) | 4);
        if (verbose()) rt_log("avatar beard: the avatar draws Mustache %u, Beard %u (picked %u, %u; cursor %d, %d)", shown[0], shown[1], st[0], st[1], hov[0], hov[1]);
    }
}
