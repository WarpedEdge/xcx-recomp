# Character creator: hairstyles

How the game's character creator builds its hairstyle list, what stores the choice, and what this port changes: every hairstyle cut for the avatar's gender is listed on every face. [game-data-tables.md](game-data-tables.md) explains how the game's tables were read. The Mustache and Beard rows are in [character-creator-beards.md](character-creator-beards.md).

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

Every hairstyle cut for the avatar's gender is listed on every face: the male faces list the 59 male hairstyles, the female faces the 63 female ones, in row order, each with the game's own icon. The designs differ per face, so a hairstyle of another face of the same gender is a new choice; in the runs it sat on the head with no fitting.

- `avatar_hair_avt` (entry of the AvtChrID getter `main+0x54674c`): while the creator is up, a row cut for the gender of the face in `UI+0x7c8` answers that face, and the getter returns at once. Every reader then counts the row as the face's own, so the grid's items, the loader's start position, the pick and the stored ResourceID all follow without further hooks. Story rows, the other gender's rows and any call outside the creator are left to the game.
- `avatar_hair_setcursor` (entry of the set-cursor `main+0x5ac570`): for the Hair grid a scroll flag of 0 becomes 1. The game's own lists fit one page; a worn hairstyle further down the longer list would otherwise start off screen.
- `runtime/creator_ui.c` keeps the creator's UI object, noted at the entry of its update (`main+0x768d50`) and of the record loader (`main+0x769ee0`, which the constructor runs before the first update). `creator_ui()` returns it only while one of them ran in the last 20 frame ticks; the set-cursor is shared widget code and the object is freed when the creator closes, so the hooks read the UI only then. Later creator pieces read their state from the same file.

## Tests

- `tests/avatar_hair_check.py` builds `tests/avatar_hair_check.c` with `runtime/avatar_hair.c` and `runtime/creator_ui.c` and runs the hooks on a made-up UI object: which rows each face lists, the scroll flag, and that nothing is answered before the creator is seen or after it is gone.
- `tests/hook_sites_test.py` checks the sites' instruction words and that a patch on a hooked entry is refused.
- In the game, by a frame-numbered input script (`XCX_INPUT_SCRIPT`) from New Game to the Hair tab: the list on a male and a female face, a pick of another face's hairstyle, and the pick kept after B, after reopening the grid and after a change of tab.

## Open

- Not checked: Windows, a real pad, the field's avatar editing (where the constructor's loader run is the case the loader-entry hook covers), an avatar loaded from the creator's own avatar save menu (`avatarmakedata`).
- The other gender's hairstyles need a fit of the hair to the other skeleton and come in a later piece.
