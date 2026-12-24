# Building Zero Mission for ADMG-101

This fork adds an ADMG-101 build to the [Metroid: Zero Mission decompilation](https://github.com/metroidret/mzm). It's the
same game with two differences: it saves through ADMG-101 instead of to the cartridge's save chip, and the difficulty menu
starts on the player's last choice. The original build is unchanged, and still gives the retail ROM exactly.

## Build it

1. Set up the decompilation as [its README](../../README.md#setup) says, with your own USA ROM as `mzm_us_baserom.gba`. You
   need WSL or Linux.
2. Take the game's data out of your ROM: `make extract`.
3. Build: `make -j$(nproc) admg`.

This writes `mzm_us.admgrom`, which runs only on ADMG-101. Only the USA version has this build. A build reproduces
exactly, so its SHA-1 (`sha1sum mzm_us.admgrom`) has to be the one in `rom-sha1.txt`.

If the build stops at the link with functions it can't find, look further up for a missing `#include`. The compile step
doesn't stop for one. After changing a header, run `make clean` first: most files aren't rebuilt for it.

## What's in the .admgrom

| Part | Made by | What it is |
|---|---|---|
| The cartridge | the linker | The game, with ADMG-101's save code in place of the original's. Addresses differ from the retail ROM's |
| The extended ROM | `tools/admgext` | Constant data past the cartridge, which only ADMG-101 can read |
| The symbol table | `tools/admgsym` | The name and place of every function and variable. ADMG-101 prepares the game from it |

`admg-meta.txt` holds what the table says about the game: its title, version and ID. **Raise the version in every release.** A
player's save carries over only to a higher version. **Never change the ID.** It's how ADMG-101 knows that two versions are
the same game, and what mods for the game name as their `game_id`.

## Where the ADMG-101 code is

Nearly everything is in files of its own, or between `#ifdef ADMG` and `#endif`, so upstream's changes merge cleanly.

| File | What it does |
|---|---|
| `include/admg_native_save.h` | The three save functions ADMG-101 provides, and the number of each part of the save |
| `admg/native_save.c` | What those functions do without ADMG-101: nothing is saved |
| `admg/sram_misc.c` | Takes the place of `src/sram_misc.c`, the file that writes to the save chip |
| `admg/preferences.c` | The last difficulty chosen: a part of the save added in build 2 |
| `src/menus/file_select.c` | Starts the difficulty menu on it, between `#ifdef ADMG` and `#endif` |
| `admg/admg.mk` | `make admg`. One line in `Makefile` includes it |
| `linker.ld` | Where the new code goes, and the memory and extended ROM that ADMG-101 adds |

## The save

The original game keeps a copy of its whole save chip in memory, changes the copy, then writes the changed part to the
chip. Every write goes through `src/sram_misc.c`: `DoSramOperation`, its slower twin `unk_fbc`, and `EraseSram`. The
ADMG-101 build replaces that file and hands the changed part to ADMG-101. The rest of the game doesn't know the difference.

- **Each part has a number, and keeps it for good.** Players' saves are matched by it. ADMG-101 treats 1 to 7 as a Pokémon
  game's save blocks, so a game's own go from 8 to 64.
- **Only add.** A later build may make a part longer at its end, and an older save reads as zeros there. It may also add a
  part, which reads as 0xFF from an older save, like an empty chip. A part can never get shorter or change its number.
  `admg/preferences.c` shows a part added in build 2: a save from build 1 has
  nothing for it, so the menu starts on Normal.
- **The game's second copies aren't saved.** It keeps two of most parts in case one is damaged. ADMG-101 keeps a backup of
  the whole save, so the second copy is filled in when the save is loaded.
- **A write that fails is tried again.** The part stays in memory, and goes with the next write.
- **A save that can't be read isn't an empty one.** The game erases a save chip it can't make sense of, so an unreadable
  save must never reach it as blank. The game runs as it does with a broken chip instead: the save stays
  as it is and nothing new is saved, though the game still tells the player that it has saved. Holding L and R at the start
  opens the game's own screen for erasing everything.
- **The chip is still tested when the game starts,** by the original code. Nothing the player does is saved there.

## Make a release

1. Raise the version in `admg-meta.txt`, run `make clean`, build, and put the new SHA-1 in `rom-sha1.txt`.
2. Check that the original still builds: `make -j$(nproc) && make check`.
3. Make the patch: `bash tools/admg101/make_bps.sh <your USA ROM> mzm_us.admgrom <out.bps>`. It checks that the patch gives
   this build exactly.
4. Release only the `.bps`. Never share a ROM, an `.admgrom` or the extracted data: they hold Nintendo's work.

A player adds their own USA ROM and the patch to ADMG-101.

## Merging upstream

`upstream` is [metroidret/mzm](https://github.com/metroidret/mzm). Merge its `main` into `admg-101`, build both ways, and play
the ADMG-101 build: save, close the game, and load. If upstream changes `src/sram_misc.c` or `struct Sram`, make the same
change in `admg/sram_misc.c`.
