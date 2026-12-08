# Character creator: Mustache and Beard styles

What the Mustache and Beard rows of the creator's Hair tab do with the facial hair head mod installed, how the game draws and stores facial hair, and what the hooks cost. The head mod itself is in [facial-hair-mod.md](facial-hair-mod.md); hairstyles and the creator's UI object are in [character-creator.md](character-creator.md). All addresses are offsets in the 2.0.0 `main`.

Status: the hooks (`recomp/avatar_beard.py`, `runtime/avatar_beard.c`) are for the 2.0.0 `main` only and exist only in builds lifted with `gen.py --avatar-hair-hook`; release builds do not pass it, so players see nothing of this yet. Checked in the game on Linux by scripted input on male faces 0 and 3, with and without the mod, and on a build without the flag; nothing was run on Windows, with a real pad, or on the other male faces. In the field the player's own avatar (on foot and in a Skell's cockpit) shows its picks, checked on Linux on one save in NLA's Commercial District ("The field"); a cutscene's copy of the avatar, party members and hired avatars show the game's own facial hair with the mod's numbered styles off. The fit of the mod's meshes to a field face and the hair fit are not part of this.

## What the player gets

With the mod installed and enabled, every male face (0 to 6) has both rows, and the Mustache grid holds none plus one item per mustache style, the Beard grid none plus one item per beard style. The counts are the `upper` and `lower` lines of the mod's `facial-hair-styles.txt`, limited to 4 and 8 (the most `tools/beard_mod.py` builds). Style n is the same shape on every face ([facial-hair-mod.md](facial-hair-mod.md), "The style list").

- The cursor on an item shows that style on the avatar; A picks it and the game's check mark moves to it. B, another category, another tab and opening the grid again keep the pick, and the grid opens with the cursor on it.
- Icons: every style item shows the game's own icon of the face's second item (its own facial hair). There is no picture per style and no number. The rows are usable without pictures because the avatar shows the item under the cursor; telling styles apart in the grid needs the cursor. Pictures per style come later.
- Female faces, and every face without the mod, have the game's own rows.

Without the mod the game's `HigeType` per male face is 0, 1, 1, 2, 2, 2, 2 (0: no facial hair rows, 1: Beard only, 2: both), so faces 0 to 2 lose rows the mod gives them.

## How the game draws and stores facial hair

- A head's facial hair is named components: `higeUA` to `higeUD` for the mustache, `higeDA` to `higeDD` for the beard. The game draws such a mesh only while its component's float is 1. The model controller's facial-hair loop (`main+0x32c8a4`, controller in x0) finds the components by name and the setter `main+0x962e24` stores the float (x0 the finder, w1 the index, s0 the value; entries of `0xb0` bytes at the finder's `+0x10`, the float at `+0xa4`, the count at `[finder]+0x74`).
- The choice is two bits of the avatar record, byte `+0x57` bits 5 (Mustache) and 6 (Beard): on or off, no style number. The creator's words are `UI+0x714` and `+0x718`; the record loader (`main+0x769ee0`) sets them to 0 or 1 on every apply.
- The grid's item loop (`main+0x76dd90`) loops over a vector of item ids, two for these grids. The pick handler (`main+0x778b90`) stores the picked item in `UI+0x714` or `+0x718`.
- The category list asks the face's `HigeType` (reader `main+0x5461e8`, return address `main+0x76d814`) to decide which rows the face has.

The mod adds numbered components `higeU<n>` and `higeD<n>` to the seven male heads. They start at 1, and the game never sets them.

## What the hooks do

- **Rows.** Asked by the category list, a male face's `HigeType` is 2 while the mod's manifest has styles.
- **Grids.** After the `ldp` that loads the id vector's begin and end, the end moves so the loop runs once per item; an item past the vector gets the vector's second id, which is where its icon comes from.
- **Picks.** The pick handler's item is kept. The creator UI's update writes it back to `UI+0x714` and `+0x718` (the record loader collapses them), which keeps the check mark and the grid's cursor on it.
- **Preview.** While a Mustache or Beard grid has the focus (`UI+0x758`), the update reads the grid's cursor. When the item the avatar should draw changes, it sets bit 2 of the controller's dirty word (`+0x2c0`; controller `[[[UI+0x69b30]+0x28]+0x7e8]`) so the facial-hair loop runs again. A new controller (after a hairstyle or colour change) counts as a change.
- **Components.** Each time the loop sets a `hige` component, the hook sets the head's whole list: on the creator's avatar the numbered component of the item picked or under the cursor is 1 and every other `hige` component is 0, the game's own included. On any other model the numbered components are 0 and the game's own are left to the game, so a hired avatar or NPC on the same head file never shows every style at once.
- **Records.** The record loader's hook tells a preset, an edit and a saved avatar apart. A record that differs from the last in at most 6 bytes (a slider step) is the player's edit and keeps the picks. The first record that differs in more after the base selection is the preset the player chose and starts with what it says: a face's own style (faces 3 to 6) or style 1 when its bit is on. Any later record that differs in more is a saved avatar, which gets its line of the picks file, or the same avatar with another hairstyle, which keeps the picks. Records the game loads while the cursor is on an item are previews and change nothing.
- Going back to the base selection clears everything.

## The picks file

`<profile>/facial-hair.txt`. The first line is `xcx-facial-hair-sidecar 1`, then one line `<key> <Mustache style> <Beard style>` per avatar, the line used the longest time ago first. The key is an FNV-1a hash of the avatar record (the `0x94` bytes at `UI+0xac`) without the two on/off bits.

- It is written when a pick changes, when an edit renames the line this visit added, and when loading a saved avatar moves its line last. An edit renames only a line this visit added; a line the file had before (a saved avatar's) is never renamed.
- It holds at most 512 lines. A new line beyond that drops the one used the longest time ago, with a log line.
- A file this build cannot read whole is left as it is, and the picks of that run are not kept (one log line): another first line, more than 512 lines, or a file that exists but cannot be read. Lines that are not ours (another shape, a style above the limits) are skipped and dropped at the next write.
- Limits: two avatars whose records differ only in the two bits share a line. An avatar saved from the creator's save list and then edited in the same visit keeps its old line and gets a new one when a style is picked again.

## The field

The game keeps the player's avatar record in its game data object (the pointer at `main+0x1DC1408`, the one `runtime/mod_state.c` reads), `0xf8` bytes in, in the `0x94` byte layout the creator edits. Its key finds the line the creator wrote, so the field needs no file of its own. `runtime/avatar_beard.c` reads that record at most once every 30 ticks while facial-hair loops run, and only while the picks file has a style for it does it ask which model is the player's.

Which model is the player's is `runtime/player_model.c` (`player_model_is_players`), the one place that answers it:

- Every avatar model the game builds has a holder record: the controller's address, then the word `0x0000010100000008`, and 96 bytes before the controller's address a pointer to the request the model was built from. The request's first word is the vtable at `main+0x1c4a368`, and its name is inline at `+0x20`: `myAvatar` for the player on foot, `cockpit_myAvatar` in a Skell's cockpit.
- Nothing points from a controller to its holder. Every holder record seen sits `0xb28` bytes into a 4 KiB page of the alias region, so a controller not known yet is looked for by reading that one word of each mapped page within 32 MiB of it (`mem_alias_runs` in `runtime/memory.c`, which holds the memory lock for a few thousand pages at a time and skips pages the game has not mapped).
- Every holder a look finds is kept, the player's and the others', up to 256; a look keeps at most 64. Each answer reads its holder again first: a model built later at the same address has a holder of its own, so an answer never outlives its model. A full list is logged and starts again.
- The question is asked once per facial-hair loop, for a male avatar's controller only (flags `+0x2bc` & `0x1c` is `0xc`), and only while the player's record has a style. A model whose holder is not found keeps the game's look.

What was measured (Linux, the template save, NLA Commercial District, several boots):

| | |
|---|---|
| Holder records found | 1 to 3 per boot, all avatars; NPC models have none |
| Holder distance from its controller | `+0x41718` (on foot), `+0x811718`, `+0xc81318` (cockpit); every one within 32 MiB, one of them farther than 16 MiB |
| One look (32 MiB either side) | 6,000 to 12,000 mapped pages, 200 to 370 µs |
| Names seen | `myAvatar`, `cockpit_myAvatar` |

Evidence: `main` holds the string `myAvatar` once (`main+0x1787414`), passed to `main+0xfb4` from three places between `main+0xc3b34` and `main+0xc3d18`, and the format `cockpit_%s` (`main+0x177f33e`); the requests read in the game carry those names. The `0xb28` offset is measured only: every holder seen ended in it and named its controller, and the code that allocates holders was not read. A holder elsewhere is not found and that model keeps the game's look; the trace logs the farthest holder found, so a change shows.

Limits: the dirty bit cannot rerun the facial-hair loop from inside it, so a model asked about before its holder exists stays unstyled until the game builds it again. A Skell's cockpit copy and the on-foot model each get their own look.

## What the hooks cost

| Hook | Runs | Cost |
|---|---|---|
| Component setter entry `main+0x962e24` | each time any model's controller sets a named head component: when a model is built and when its dirty bit is set, not per frame | a name that is not `hige*`: three loads and a 4-byte compare. A `hige*` name: one pass over the head's components (a few dozen) |
| Facial-hair loop entry `main+0x32c8a4` | once per loop run | one thread-local store |
| `HigeType` reader entry `main+0x5461e8` | each call of the reader | one compare of the return address |
| Grid item loop, after two instructions per grid | while a Mustache or Beard grid is built | one call per item |
| Pick handler, record loader | once per pick or apply | a record hash; a file write only when something changed |
| Component setter, field | as above, outside the creator | without picks for the player's record: one atomic load and a compare, and at most once per 30 ticks a record hash and a lookup under a lock. With them: one question per facial-hair loop of a male avatar, a bsearch and a 112-byte read when the model is known, else one look (200 to 370 µs) |
| Creator UI update `main+0x768d50` (`runtime/creator_ui.c` calls `avatar_beard_tick`) | each frame while the creator is up; never otherwise, since it is the creator's own update | without the mod: one atomic load and a compare. With it: about twenty loads, no file access |

The manifest is read once at start and again only when the enabled mods change (`romfs_mods_generation`).

## A mod without the hooks

The numbered components start visible, so the head mod on a build without these hooks would show every style at once on every male head. `runtime/romfs_mods.c` leaves a mod folder that holds `facial-hair-styles.txt` out of the enabled mods on such a build and logs `... is a facial hair head mod, and this build has no facial hair hooks: left out`. The build knows it has the hooks from `avatar_beard_config.h`, which `gen.py` writes next to the generated code (`AVATAR_BEARD_HOOKS`: 1 with `--avatar-hair-hook` on the verified 2.0.0 `main`).

## Tests

- `python tests/avatar_beard_check.py`: the hooks on a made-up UI object, controller and head, with a real mod folder and profile under `build/test`. It covers the manifest (counts, limits, version, long lines, read again on a list change), the counts and ids, picks, loads, renames, the picks file's order, eviction, skipped lines and refused files, the component sweep on the creator's avatar and on another model, the cursor, `HigeType`, and the mod taken away.
- `python tests/avatar_beard_check.py` (`field` mode): the player's picks on a made-up game data record and three controllers: no picks asks nothing, the record is read again after 30 ticks, one question per loop, the picks on the player's model only, a party member, a copy and a female avatar left to the game.
- `python tests/player_model_check.py`: holder records on a made-up alias region: the player on foot and in a cockpit, a party member, a holder too far, a request that is not one, a page not mapped, a model built again for someone else, a look over its cap and a full list.
- `python tests/romfs_mods_test.py`: a facial hair head mod is left out of a build without the hooks; the same folder without its manifest is served.
- `python tests/hook_sites_test.py`: every hooked instruction and the patch refusal.
- Test key `XCX_BEARD_TRACE=1` (needs the test hooks): logs the picks, the records loaded, what the avatar draws, and every 600 ticks how often the hooks ran.
- In the game: the tools repository's `scenarios/creator_shots.py` starts in the creator with a frame-numbered input script and a mod folder (which needs a `romfs-enabled.txt` naming the mod).
