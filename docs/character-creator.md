# Character creator: hairstyles

How the game's character creator builds its hairstyle list, what stores the choice, and what this port changes: every hairstyle of both genders is listed on every face, and a hair cut for the other gender is fitted to the wearer's head. [game-data-tables.md](game-data-tables.md) explains how the game's tables were read.

Status: the tables and code were read for the 2.0.0 `main`. The hooks (`recomp/avatar_hair.py`) are for the 2.0.0 `main` only and exist only in builds lifted with `gen.py --avatar-hair-hook`; release builds do not pass it, so players see nothing of this yet. Checked in the game on Linux by scripted input; nothing was run on Windows or with a real pad.

## How the game builds the list

- The creator is one screen: New Game and the field's avatar editing use one creator class (built at `main+0x767eb0`). Its UI object's per-frame update is `main+0x768d50`.
- Hairstyles are rows of `ITM_AvatarHairList` (141 rows: `ResourceID`, `AppResourceID`, `AvtChrID`, `IconID` and a name and caption id). The getters are `main+0x5466b4` ResourceID, `0x546700` AppResourceID, `0x54674c` AvtChrID, `0x546798` IconID. `MNU_AvatarCharList` has the 14 base faces (0 to 6 male, 7 to 13 female).
- The creator lists the rows whose `AvtChrID` equals the base face it edits, the UI's word `+0x7c8`, and looks at nothing else. Four functions call the AvtChrID getter, all in the creator: the record loader `main+0x769ee0`, the grid's item loop `main+0x76dd90`, `main+0x770e70`, and the list builder `main+0x7799b0`. The first three compare with `+0x7c8`; the builder compares with the face it is given, which its callers read from `+0x7c8` or work out from `+0x7cc` the same way the loader does.
- The record loader (UI in x0, the avatar record in x1) sets `+0x7c8` from `+0x7cc`, then walks the rows that pass the compare and stores the position of the one whose ResourceID equals the record's (`record+0x46`) as `UI+0x70c`, the grid's start position. It runs from the creator's constructor (before the first update) and on every apply.
- The grid (`UI+0x3f38`) has its own item array (12-byte entries: kind, row, flags at `+0x850` to `+0x858`), built in row order by `main+0x76dd90`, which then hands `+0x70c` to the grid's set-cursor `main+0x5ac570` (grid in x0, item in w1, scroll flag in w2).
- The choice is stored as the hairstyle's `ResourceID`, not as a position. `avatarmakedata` (the creator's save menu) and the character record carry it with `FaceID`, `HairBaseID`, `HairOptionID` and the colours.

Hairstyles per face (the game's own lists) and which preset wears which face. The presets are counted in the creator's first screen, per gender.

| Presets (male) | Face | Rows | | Presets (female) | Face | Rows |
|---|---|---|---|---|---|---|
| 1, 2 | 0 | 1 to 8, 134 | | 1, 2 | 7 | 57 to 64, 138, 140 |
| 3, 4 | 1 | 9 to 16, 135 | | 3, 4 | 9 | 73 to 80, 137 |
| 5, 6 | 2 | 17 to 24, 136 | | 5, 6 | 8 | 65 to 72, 139 |
| 7, 8 | 3 | 25 to 32 | | 7, 8 | 10 | 81 to 88, 133, 141 |
| 9, 10 | 4 | 33 to 40 | | 9, 10 | 11 | 89 to 97 |
| 11, 12 | 6 | 49 to 56 | | 11, 12 | 12 | 98 to 105 |
| 13, 14 | 5 | 41 to 48 | | 13, 14 | 13 | 106 to 113 |

59 male hairstyles (rows 1 to 56, 134 to 136) and 63 female ones (rows 57 to 113, 133, 137 to 141), none on two faces. Rows 114 to 132 are the story characters' (`AvtChrID` 14 to 32, no name, caption or icon) and are never listed.

## What this port changes

Every hairstyle of both genders is listed on every face: 122 hairstyles, the wearer's gender first (59 male or 63 female), then the other gender's, each half in row order and each with the game's own icon. The designs differ per face, so a hairstyle of another face of the same gender is a new choice; in the runs it sat on the head with no fitting. A hair of the other gender is cut for the other skeleton and is fitted ("Fit of a hair cut for the other gender" below).

- `avatar_hair_avt` (entry of the AvtChrID getter `main+0x54674c`): while the creator is up, a creator row (rows 1 to 113 and 133 to 141) answers the face in `UI+0x7c8`, and the getter returns at once. Every reader then counts the row as the face's own, so the grid's items, the loader's start position, the pick and the stored ResourceID all follow. Story rows and any call outside the creator are left to the game.
- `avatar_hair_items` (after `main+0x76de70`, where the item loop has built the grid's items in row order and is about to hand the worn position in w1 to the set-cursor): the items are put in the grid's order, and each item of the other gender gets the other value of the gender word as its flags (`+8`). The cell pane picks its sub-pane by the item's kind and flags (`main+0x5a8400`, called from the item setter `main+0x5ac2b0`), so those cells are drawn from the other gender's icon sheet: the game's own icon of the row, with nothing drawn over it. The game uploads that sheet when a cell of it is first drawn. The hook then stores the worn hairstyle's position in the new order to `UI+0x70c` and returns it for w1. Items that are not the full list in row order are left alone.
- The worn hairstyle is kept as a row, because `UI+0x70c` counts in row order when the record loader wrote it and in the grid's order when the pick handler wrote it. `avatar_hair_picked` (after the pick handler's store at `main+0x778c10`, the row in x21) notes the picked row; the record loader's entry (`avatar_hair_loaded`) forgets it, so the loader's word is read in row order again. A pick is an apply, so the loader runs right after it; reopening the grid then builds no items and hands the loader's word straight to the set-cursor, so `avatar_hair_setcursor` turns that word (while no worn row is known) into the worn hairstyle's place in the grid's order, as `avatar_hair_items` does.
- `avatar_hair_cats` (after `main+0x76dd54`, where the hair tab's category list `UI+0x2918` is built): the Style row shows the worn hairstyle's icon from an item of its own (36 bytes: the row at `+4`, kind 6 at `+0xa`, icon kind 5 at `+0xc`, a flags byte at `+0xe`); the hook gives that byte the row's gender the same way.
- `avatar_hair_setcursor` (entry of the set-cursor `main+0x5ac570`): for the Hair grid a scroll flag of 0 becomes 1. The game's own lists fit one page; a worn hairstyle further down the longer list would otherwise start off screen.
- `runtime/creator_ui.c` keeps the creator's UI object, noted at the entry of its update (`main+0x768d50`) and of the record loader (`main+0x769ee0`, which the constructor runs before the first update). `creator_ui()` returns it only while one of them ran in the last 20 frame ticks, or while the creator's "Discard current edits" question is on screen (the update stops then; the UI's state word `+0x68` reads 41, read only while its page is committed and for at most 7200 ticks); the set-cursor is shared widget code and the object is freed when the creator closes, so the hooks read the UI only then. Later creator pieces read their state from the same file.

### Fit of a hair cut for the other gender

A hair model keeps one inverse bind matrix per skin bone (the skin's bone table at `skin+0x130`, `0xb8` bytes per bone, the name's offset in the first word, the matrix at `+0x38`, four columns with the translation in the last). The game skins the hair as pose(wearer's bone) times that inverse. The skeletons differ by gender: `JU_head` stands at 1.608 m on the male one and 1.643 m on the female one, and the hair bones `DJ_hair*` sit about 5 cm higher on the male one. A hair cut for the other gender therefore floats or sinks by the difference, which shows as a bare patch on the crown.

- `avatar_hair_pose` (after `main+0x317a60`, the pose feed's store of one skin bone's pose) keeps a copy of the creator's male and female skeleton: a skeleton file (`BC`) of more than 100 bones whose head joint stands at 1.595 to 1.62 m (male) or 1.635 to 1.655 m (female). Other skeletons of that size exist, so the height decides. It is not gated on the creator: the game poses both bodies on the gender and preset screens, before the creator's UI object exists, and in a run on face 0 the feed did not run once while the creator was up.
- `avatar_hair_tick` (the creator update's entry) notes the hairstyle on show: the one under the grid's cursor while the Hair tab's Style grid has the focus (the creator previews it), else the worn one. Once a hairstyle of the other gender has been on show for a face, the fit stays on for that face, since the worn model may still be the other gender's.
- `avatar_hair_ibind` (after `main+0x9bca1c`, the palette builder's last load of a bone's inverse bind into v2, v3, v4 and v6) gives each bone of a hair cut for the other gender the inverse of the wearer's own bind of the bone with the same name; a bone the wearer lacks moves with the head joint. A model is a hair when it has `DJ_hair` bones and no `FC_face` bone (a head model has both). It is cut for the other gender when the hairstyle on show is, or when its head joint or most of its hair bones sit 2.5 to 20 cm off the wearer's. A hair of the wearer's gender keeps its own bind.
- On a male head the female hair's scalp cap (the head joint's bone) is scaled x1.06 about the head joint and moved 2.8 cm back, and the side locks' bones (`DJ_hairS*`) 5 mm up and 4.3 cm back: the ear notch of a female cut sits further forward than a male ear. On a female head 13 male hairstyles (rows 26, 33, 34, 44 to 47, 49, 50, 53 to 56) are scaled 5 to 16 percent, tilted up to 4 degrees and moved up to 2 cm about the middle of the skull (`runtime/avatar_hair_fits.inc`, found by hand on face 7 and looked at on faces 8, 10 and 12): their stubble layer sat inside the wider female skull and skin showed.
- The decision per bone is kept (`bone_fit`) and redone only when the bone's matrix, its skin, the hairstyle on show or a kept skeleton changes, so a frame costs a lookup per bone. `XCX_HAIR_FIT=0` turns the fit off.

Cost per frame, with the fit on:

- `avatar_hair_pose` runs for every skin bone the pose feed stores, everywhere. A bone of a skeleton the thread has already looked at in this frame costs about ten loads (the skin, its model's magic word, the skeleton's address) and a compare against four remembered skeletons. Once per frame and thread per skeleton it takes a fingerprint (a load per bone) and looks it up among the last 32 skeletons read; only a skeleton not seen before is read in full (about 150 bones, parents first) and copied when it is a creator body that changed.
- `avatar_hair_ibind` runs for every bone of every skinned model. It returns after one load when no hairstyle of the other gender has been on show for the face, which is every frame outside the creator and every frame of a creator that shows only same-gender hairstyles. Otherwise it takes a lock and compares the bone's cached entry: 64 bytes and five words.
- `avatar_hair_tick` runs once per frame in the creator and returns after a few loads when the face and the hairstyle on show are the same as the frame before.

Measured with temporary counters on an i7-12700K, 60 frames a second, the counters' own work included (two `rdtsc` and two atomic adds per call): on the preset screens before the creator the pose hook ran about 560 times a frame at about 120 cycles a call, took about 3 fingerprints a frame and read 4 skeletons in all; it did not run while the creator was up or in the field after a save was loaded. The bind hook ran about 125 times a frame in the creator and 200 in the field at about 140 cycles a call when nothing of the other gender was on show, and about 120 times a frame at about 480 cycles a call (about 8 of them replaced) with a male hairstyle on a female face.

The fit is the creator's only. A hairstyle of the other gender worn in the field keeps the hair's own bind there and floats or sinks; the field's fit is a later piece.

## Tests

- `tests/avatar_hair_check.py` builds `tests/avatar_hair_check.c` with `runtime/avatar_hair.c` and `runtime/creator_ui.c` and runs the hooks on a made-up UI object: which rows each face lists, the grid's order, flags and worn position on six faces, the Style row's flags, the scroll flag, and that nothing is answered before the creator is seen or after it is gone. For the fit it builds a male and a female skeleton and hair models of both genders: the binds a female hair gets on a male head (a matched bone, the cap, a side lock and a bone the skeleton lacks), a male hair with and without a table entry on a female head, a head model and a same-gender hair left alone, and nothing fitted after a face change, outside the creator or with `XCX_HAIR_FIT=0`.
- `tests/hook_sites_test.py` checks the sites' instruction words and that a patch on a hooked entry is refused.
- In the game, by a frame-numbered input script (`XCX_INPUT_SCRIPT`) from New Game to the Hair tab, on male face 0 and female face 7: the other gender's hairstyles after the wearer's with the game's icons, a hairstyle of the other gender previewed and picked with the fit on, the fit kept while the discard question is up, after Cancel, after B, after a change of tab and after reopening the grid (cursor and check mark on the picked hairstyle), and the same-gender hairstyles unchanged.

## Open

- Not checked: Windows, a real pad, the field's avatar editing (where the constructor's loader run is the case the loader-entry hook covers), an avatar loaded from the creator's own avatar save menu (`avatarmakedata`).
- A hairstyle of the other gender worn in the field is not fitted yet.
